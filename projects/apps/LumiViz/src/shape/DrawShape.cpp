/**
 * @file Zeichenform.cpp
 * @brief Klang aus einer Form: eine Zeichnung zum Zeichnen aufbereitet (s. Header)
 */

#include "shape/DrawShape.hpp"

#include <QColor>

#include <algorithm>
#include <cmath>
#include <limits>

namespace lumi::shape
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

void ensureSeries(DrawContour& contour)
{
    if (contour.hasSeries) return;
    contour.series = series(contour.points);
    contour.hasSeries = true;
}

}  // namespace

DrawShape drawShape(const Drawing& drawing)
{
    DrawShape form;
    double left = std::numeric_limits<double>::max();
    double right = std::numeric_limits<double>::lowest();
    double bottom = std::numeric_limits<double>::max();
    double top = std::numeric_limits<double>::lowest();
    for (const Contour& k : drawing.contours)
    {
        DrawContour z;
        z.points = sample(k.path);
        if (z.points.empty()) continue;
        z.id = k.id;
        z.selected = k.selected;
        const QColor color(k.color);
        if (color.isValid())
        {
            z.red = static_cast<float>(color.redF());
            z.green = static_cast<float>(color.greenF());
            z.blue = static_cast<float>(color.blueF());
        }
        for (const Point& p : z.points)
        {
            left = std::min(left, p.real());
            right = std::max(right, p.real());
            bottom = std::min(bottom, p.imag());
            top = std::max(top, p.imag());
        }
        form.contours.push_back(std::move(z));
    }
    if (form.contours.empty()) return form;

    // alle gemeinsam: die Mitte des Rahmens in den Nullpunkt, die laengere Seite auf −1 … 1
    const Point center{(left + right) * 0.5, (bottom + top) * 0.5};
    const double half = std::max(right - left, top - bottom) * 0.5;
    const double mass = half > 0.0 ? 1.0 / half : 1.0;
    for (DrawContour& z : form.contours)
        for (Point& p : z.points) p = (p - center) * mass;
    return form;
}

std::vector<std::size_t> addressedContours(const DrawShape& form, int contour)
{
    std::vector<std::size_t> slotList;
    for (std::size_t i = 0; i < form.contours.size(); ++i)
    {
        const DrawContour& z = form.contours[i];
        if (contour == 0 ? z.selected : z.id == contour) slotList.push_back(i);
    }
    return slotList;
}

const std::vector<Point>& outlineOf(DrawContour& contour, double harmonics, int points)
{
    if (contour.outlineHarmonics == harmonics && static_cast<int>(contour.outline.size()) == points)
        return contour.outline;
    ensureSeries(contour);
    contour.outline = outline(contour.series, harmonics, points, /*mitMitte=*/true);
    contour.outlineHarmonics = harmonics;
    return contour.outline;
}

PhasorImage phasorImage(DrawContour& contour, double roundTrip, double harmonics)
{
    ensureSeries(contour);
    const Series& r = contour.series;
    PhasorImage image;
    Point place = r.center;
    image.arms.push_back(place);
    const Point rotate = std::polar(1.0, 2.0 * kPi * roundTrip);
    Point pointer{1.0, 0.0};
    for (int k = 1; k <= r.harmonics(); ++k)
    {
        const double g = weight(harmonics, k);
        if (g <= 0.0) break;
        pointer *= rotate;
        const auto slot = static_cast<std::size_t>(k - 1);
        for (const Point& arm : {g * r.plus[slot] * pointer, g * r.minus[slot] * std::conj(pointer)})
        {
            image.circles.push_back(Circle{place, std::abs(arm)});
            place += arm;
            image.arms.push_back(place);
        }
    }
    return image;
}

}  // namespace lumi::shape
