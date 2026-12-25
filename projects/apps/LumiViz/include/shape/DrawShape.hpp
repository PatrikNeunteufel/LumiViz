/**
 * @file DrawShape.hpp
 * @brief Sound from a shape: a drawing prepared so that an image can
 *        draw it — all contours fitted in together, per contour the
 *        series, the outline and the circles that draw it
 *        (docs/audio/Shape_Konzept.md §10; stage 19b, the node Shape)
 *
 * The series of a contour for the sound lies around the origin and is brought to
 * full level (`normalized`). An image needs something else: every
 * contour **at its position in the drawing**, all at the same scale. Here
 * the whole drawing — including the contours without a check mark — is placed into the
 * square −1 … 1; which contour is drawn therefore does not change where the
 * others are.
 *
 * Two things are expensive, and both are remembered: the series of a contour (once,
 * at the first drawing) and its outline (anew only when Harmonics or the
 * number of points change).
 *
 * No widget, no OpenGL, no Qt application.
 */
#pragma once

#include "shape/Contour.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace lumi::shape
{

/// A contour of the drawing, prepared for drawing.
struct DrawContour
{
    int id = 0;
    bool selected = true;
    float red = 1.0f;  ///< the color of the contour, 0 … 1
    float green = 1.0f;
    float blue = 1.0f;
    /// Sampled (`kSamplePoints`), y upward, placed into −1 … 1 together with all
    /// contours of the drawing.
    std::vector<Point> points;

    // --- remembered, comes into being at the first drawing ------------------
    bool hasSeries = false;
    Series series;
    double outlineHarmonics = -1.0;
    std::vector<Point> outline;
};

/// A drawing, prepared for drawing.
struct DrawShape
{
    std::vector<DrawContour> contours;  ///< in the order of the list

    [[nodiscard]] bool empty() const { return contours.empty(); }
};

/// Prepare the drawing: sample every contour, fit all in together.
/// Contours without a path are dropped.
[[nodiscard]] DrawShape drawShape(const Drawing& drawing);

/// The slots of the contours that `contour` means: 0 = every one with a check mark, otherwise the
/// one with this id (also without a check mark). Empty = none.
[[nodiscard]] std::vector<std::size_t> addressedContours(const DrawShape& shape, int contour);

/// The outline of the contour with `harmonics` partials as a closed path of
/// `points` points, at its position in the drawing. Remembered until one of the
/// two values changes.
const std::vector<Point>& outlineOf(DrawContour& contour, double harmonics, int points);

/// A circle of the epicycle drawing.
struct Circle
{
    Point center;
    double radius = 0.0;
};

/// The circles and arms that draw the contour, with the pen at position
/// `roundTrip` (0 … 1). The first circle sits at the center of the contour, every
/// further one on the rim of the previous one; the order is +1, −1, +2, −2, ….
/// `arms` is the path from the center via all circles to the tip — its last
/// point is the point of the outline at this position.
struct PhasorImage
{
    std::vector<Circle> circles;
    std::vector<Point> arms;
};
[[nodiscard]] PhasorImage phasorImage(DrawContour& contour, double roundTrip, double harmonics);

}  // namespace lumi::shape
