/**
 * @file SvgContours.hpp
 * @brief Sound from a shape: the contours of an SVG (docs/audio/
 *        Shape_Konzept.md §8; stage 20b; decisions Patrik S1 a, S120, and
 *        O2 a, S122)
 *
 * **The way (S1 a):** Qt Svg does not hand out the paths of an SVG but it does
 * draw them. `QSvgRenderer` therefore draws to a paint device of our own that
 * paints nothing and records every call — paths, rectangles, circles,
 * polygons, with the placement (translation, rotation, size) already applied, in
 * the coordinates of the viewBox. Evidenced in test_ShapeEvidence.cpp.
 *
 * **The contours (O2 a):** every subpath becomes a contour, and so does a hole;
 * an open one is closed with a straight line segment. The color is the
 * fill, without fill the stroke — if all share the same one, it stays empty
 * and the contours get the colors of the series (O3 a, Patrik S122); what is invisible is dropped —
 * QPainter does not even pass it on. Qt Svg does not know colors via CSS variables
 * (`var(--x)`): such paths are invisible and missing.
 * If there are more than `kContoursMax`,
 * the longest remain (by length of the outline — open lines have no
 * area); initially all have the check mark if there are at most
 * `kSvgAllSelected`, otherwise only the longest.
 *
 * No widget. Qt Svg needs no running application for reading; the tests
 * run with a `QApplication` nevertheless (fonts for `<text>`).
 */
#pragma once

#include <QByteArray>
#include <QPainterPath>
#include <QRectF>
#include <QString>

#include <vector>

namespace lumi::shape
{

/// Up to this many contours all have the check mark initially — an instrument
/// carries this many layers (`loop::kLayersMax`), more cannot be
/// played individually with As layers.
inline constexpr int kSvgAllSelected = 8;

/// A contour from the SVG.
struct SvgPart
{
    QPainterPath path;     ///< closed, in the coordinates of the viewBox (y downward)
    QString color;         ///< `#rrggbb`; empty = all contours of the file have the same color (O3 a): take those of
                           ///< the series
    bool open = false;    ///< was open and has been closed with a line segment
    double length = 0.0;   ///< Length of the outline
    bool selected = true;  ///< the check mark as O2 a sets it initially
};

struct SvgContours
{
    bool loaded = false;          ///< false = not an SVG file or not readable
    std::vector<SvgPart> parts;    ///< in the order of the file
    int dropped = 0;           ///< this many shorter ones beyond `kContoursMax` were dropped
    QRectF frame;                 ///< die viewBox
};

/// The contours of an SVG from its content.
[[nodiscard]] SvgContours svgContours(const QByteArray& content);
/// The same from a file.
[[nodiscard]] SvgContours readSvgContours(const QString& file);

}  // namespace lumi::shape
