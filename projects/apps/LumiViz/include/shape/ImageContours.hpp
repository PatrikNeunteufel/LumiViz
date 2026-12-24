/**
 * @file ImageContours.hpp
 * @brief Sound from a shape: contours from an image — divide the image into
 *        areas, the rim of every area is a contour (docs/audio/
 *        Shape_Konzept.md §8; stage 20c; decisions Patrik K1 a, K2 a, S120)
 *
 * **The way (K1 a):** the image is scaled down to an edge of at most `kImageEdgeMax`
 * pixels, blurred on request (**Smooth**), and every pixel is assigned to
 * one of `levels` classes — by **Brightness**, **Colour** or
 * **Transparency** (**Split by**, **Levels**). Connected pixels of a
 * class (four neighbors each) are an area; an area below **Min size**
 * merges into its largest neighbor. The rims of the areas are walked along
 * the edges of the pixels — every rim is closed by itself —
 * and simplified with Douglas-Peucker as **Detail** says. A rim
 * shared by two areas (the hole of the one is the outline of the other)
 * comes once.
 *
 * **The rules (K2 a):** a hole is a contour of its own; a contour that touches
 * the image border comes with `rim` and is initially not selected; the
 * `kContoursMax` largest ones (by area) remain, the others are counted by
 * `dropped`; initially selected is the largest one that does not touch the
 * border. With D4 b a contour from an image is a path of line segments only.
 *
 * Coordinates: the pixels of the scaled-down image, y downward. No widget,
 * no Qt application (QImage computes without one; only loading JPEG and other
 * formats needs the plugins of a running application).
 */
#pragma once

#include <QImage>
#include <QJsonObject>
#include <QPainterPath>
#include <QString>

#include <vector>

namespace lumi::shape
{

/// For detection the image is scaled down to an edge of at most this many pixels (K2 a).
inline constexpr int kImageEdgeMax = 1024;

/// What the image is divided by (**Split by**).
enum class Division : int
{
    Color = 0,   ///< Colour: into `levels` colors
    Brightness,  ///< Brightness: into `levels` levels
    Opacity,   ///< Transparency: into `levels` levels of opacity
};

/// The controls of the group From image (K2 a).
struct ImageSettings
{
    Division division = Division::Brightness;
    int levels = 3;               ///< Levels, 2 … 8
    int smooth = 1;             ///< Smooth: blur by this many pixels, 0 … 10
    double minPercent = 0.2;  ///< Min size: areas below this (in % of the image) merge into the neighbor, 0 … 5
    int detail = 50;              ///< Detail, 0 … 100: how exactly the rim is traced

    /// How far (in pixels of the image) a rim may deviate from the walked one.
    [[nodiscard]] double tolerance() const;
    [[nodiscard]] QJsonObject alsJson() const;
    /// Reads what it knows, within its limits; the rest stays as it is.
    void fromJson(const QJsonObject& root);
    [[nodiscard]] bool operator==(const ImageSettings&) const = default;
};

struct ImageContour
{
    QPainterPath path;      ///< closed, line segments only
    double area = 0.0;   ///< in pixels of the image
    bool rim = false;      ///< touches the image border
    bool selected = false;  ///< the check mark as K2 a sets it initially
};

struct ImageContours
{
    std::vector<ImageContour> contours;  ///< the largest first
    int dropped = 0;               ///< this many smaller ones beyond `kContoursMax`
    QSize size;                     ///< the scaled-down image
};

/// The image for detection: edge at most `kImageEdgeMax`, ARGB32.
[[nodiscard]] QImage imageForDetection(const QImage& image);

/// The contours of an image that `imageForDetection` has prepared.
[[nodiscard]] ImageContours imageContours(const QImage& image, const ImageSettings& settings);

}  // namespace lumi::shape
