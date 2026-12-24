/**
 * @file Contour.hpp
 * @brief Sound from a shape: the drawing made of contours, its file
 *        `.lvcontour` and the series that turns a contour into a wave
 *        (docs/audio/Shape_Konzept.md §5, §7; stage 19a; decisions Patrik
 *        S120: F1 a, D1 a, D2 a, D3 a, D4 b)
 *
 * A **drawing** records what is made in the Edit shape window: all
 * contours, each with a color and the check mark "selected", their order, the choice of
 * As layers or As one path, the kind of jumps and the origin (D1 a).
 * A **contour** is a closed path of line segments and curves in the
 * coordinates of the drawing (D4 b) and carries a **fixed id**: an
 * instrument refers to the file and the contour by this number (D3 a) — if
 * a contour is deleted, the others do not shift.
 *
 * The file is stored like instruments and samples (D2 a): bundled ones under
 * `asset/contours`, referred to by name (`heart`), own ones in the user folder
 * under `contours` as `user:<name>`, a file in a free place by its path. The
 * folder is not under `loop`: the visuals read it too.
 *
 * The **calculation** (§5): the contour is sampled at equal distances
 * (the pen moves at constant speed), from the points `z = x + i*y` come
 * the coefficients of a Fourier series. Computed back with `harmonics` partials,
 * it gives the shape more or less exactly — that is the
 * sound control Harmonics. The file contains no coefficients: they are
 * computed on loading.
 *
 * **y points upward.** The drawing computes like the screen (y
 * downward); when sampling, y is flipped so that a scope that draws right against
 * left shows the shape upright.
 *
 * No widget, no audio engine. `QPainterPath` carries the pieces and
 * works without a Qt application (evidenced in test_ShapeEvidence.cpp).
 */
#pragma once

#include <QJsonObject>
#include <QPainterPath>
#include <QPointF>
#include <QString>

#include <complex>
#include <cstdint>
#include <vector>

namespace lumi::shape
{

/// The version that this program writes; it does not read a higher one.
inline constexpr int kContourVersion = 1;
/// The extension of the file, with dot. `.lvshape` belongs to the segment presets of the
/// Composer (F1 a).
inline constexpr const char* kContourExtension = ".lvcontour";
/// The prefix of an own drawing: `user:mein_herz`.
inline constexpr const char* kOwnPrefix = "user:";
/// A drawing carries at most this many contours (K2 a: the largest 64).
inline constexpr int kContoursMax = 64;
/// A series carries at most this many harmonics.
inline constexpr int kHarmonicsMax = 512;
/// A contour is sampled this finely for the series.
inline constexpr int kSamplePoints = 4096;

/// A closed contour of the drawing.
struct Contour
{
    int id = 0;       ///< fixed, assigned on creation; greater than 0
    QString name;          ///< as it appears in the list; empty = "Contour"
    QString color;         ///< `#rrggbb`
    bool selected = true;  ///< the check mark in the list
    /// A closed path of line segments and curves (cubic Bezier pieces),
    /// in the coordinates of the drawing — y downward, like the screen.
    QPainterPath path;

    [[nodiscard]] bool operator==(const Contour&) const = default;
};

/// What becomes of several selected contours (Z5 a; "Use as" in the window).
enum class Usage : int
{
    Layers = 0,  ///< As layers: one layer per contour
    OnePath,        ///< As one path: one after another in one round trip
};

/// Where the pen jumps from one contour to the next with As one path (B1).
enum class Jumps : int
{
    List = 0,  ///< in the order of the list, at the nearest points (default)
    Shortest,  ///< the program connects along the shortest ways
    ByHand,    ///< drawn in, `Drawing::bridgings`
};

/// A jump set by hand: from a point of one contour to a point
/// of another one (G2 a).
struct Bridging
{
    int from = 0;         ///< Id of the contour
    QPointF fromPoint;    ///< in the coordinates of the drawing
    int to = 0;
    QPointF toPoint;

    [[nodiscard]] bool operator==(const Bridging&) const = default;
};

enum class OriginKind : int
{
    Drawn = 0,
    Svg,
    Image,
};

/// Where the contours came from. The image itself is not in the file (D4 b):
/// if it is no longer in its place, the contours stay; detecting anew is possible
/// again only once it has been selected anew.
struct Origin
{
    OriginKind kind = OriginKind::Drawn;
    QString source;             ///< the name of the source file; empty for drawn ones
    QJsonObject settings;  ///< the controls of the detection (Split by, Levels, …)

    [[nodiscard]] bool operator==(const Origin&) const = default;
};

struct Drawing
{
    /// How a layer refers to it: the name of a bundled one (`heart`),
    /// an own one (`user:mein_herz`) or the path of a file. Is not
    /// in the file.
    QString name;
    QString title;  ///< as it appears in the program
    /// In the order of the list; at most `kContoursMax`.
    std::vector<Contour> contours;
    Usage usage = Usage::Layers;
    Jumps jumps = Jumps::List;
    std::vector<Bridging> bridgings;  ///< relevant only for `Jumps::ByHand`
    Origin origin;
    /// The id that the next new contour gets — greater than any
    /// that ever existed in this drawing.
    int nextId = 1;

    /// Append a contour; it gets the next id and, if none is
    /// given, a color from the series. Returns its id; 0 = the
    /// drawing is full or the path is empty.
    int newContour(const QPainterPath& path, const QString& name = {}, const QString& color = {});
    /// The contour with this id; nullptr = it does not exist (any more).
    [[nodiscard]] const Contour* find(int id) const;
    /// Remove the contour, with the bridgings attached to it. false = it did not exist.
    bool remove(int id);

    [[nodiscard]] bool operator==(const Drawing&) const = default;
};

/// The color that the contour with this id gets if none is given.
[[nodiscard]] QString contourColor(int id);

// --- the path as text ----------------------------------------------------------
// Like the path language of SVG, only with four commands and absolute coordinates:
// `M x y` (start), `L x y` (line segment), `C x1 y1 x2 y2 x y` (curve), `Z`
// (closed). Numbers as short as possible while they still come back exactly.

[[nodiscard]] QString pathAsText(const QPainterPath& path);
/// false = the text is not a path; `path` stays as it was.
bool pathFromText(const QString& text, QPainterPath& path);

// --- the file `.lvcontour` -------------------------------------------------------

/// The drawing as JSON (without `name` — that is how a layer refers to it).
[[nodiscard]] QJsonObject asJson(const Drawing& drawing);
/// Reads a drawing, everything within its limits: at most `kContoursMax`
/// contours, every id once, bridgings only between contours that exist.
/// false = not a drawing (wrong format) or a version that this
/// program does not know — then `tooNew` is set; `drawing` stays as it
/// was. `name` stays.
bool fromJson(const QJsonObject& root, Drawing& drawing, bool* tooNew = nullptr);
bool saveDrawing(const Drawing& drawing, const QString& path);
/// Reads the file; `name` becomes the path. Without a title in the file its name applies.
bool loadDrawing(const QString& path, Drawing& drawing, bool* tooNew = nullptr);

// --- where it is (D2 a) ----------------------------------------------------------

/// The folder of the bundled shapes: `asset/contours`. Empty = not found.
[[nodiscard]] QString contourFolder();
/// The bundled drawings — whatever is in the folder as `.lvcontour`, sorted by
/// title; `name` is the file name without extension. Read once and remembered.
[[nodiscard]] const std::vector<Drawing>& drawings();
/// Does `ref` refer to an own drawing (`user:<name>`)?
[[nodiscard]] bool isOwnDrawing(const QString& ref);
/// Does `ref` refer to a file in a free place (a path with the extension)?
[[nodiscard]] bool isContourFile(const QString& ref);
/// The folder of the own shapes (is not created); empty = Qt names no
/// user folder.
[[nodiscard]] QString ownContourFolder();
/// Only for tests: a different folder; empty = the real one again.
void setOwnContourFolderForTests(const QString& folder);
/// Makes the name of an own file from a title: lower case, `a`–`z`, digits and
/// `_` — the same rule as for own instruments and samples
/// (`loop::ownName`). Empty = no name can be made from it.
[[nodiscard]] QString ownContourName(const QString& title);
/// The file of an own drawing; empty = not a valid name or no folder.
[[nodiscard]] QString ownContourFile(const QString& name);
/// The own drawings, sorted by title; `name` is `user:<name>`.
/// Read anew every time.
[[nodiscard]] std::vector<Drawing> ownDrawings();
/// Write an own drawing to the user folder (creates it).
/// `drawing.name` becomes `user:<name>`. false = not a valid name or not
/// writable.
bool saveOwnDrawing(Drawing& drawing, const QString& name);
/// Delete an own drawing. false = there was none.
bool deleteOwnDrawing(const QString& name);
/// The drawing that a layer refers to: a bundled one by name, an
/// own one as `user:<name>` or a file by its path. false = not found
/// or not readable.
bool getDrawing(const QString& ref, Drawing& drawing, bool* tooNew = nullptr);
/// Counts every writing and deleting of a drawing and every change of the
/// folder of the own ones (stage 20a): whoever has read a drawing and remembers the
/// number sees whether to read again — even with the same reference.
[[nodiscard]] std::uint64_t drawingVersion();
/// Own files may have changed (an import, S125): advance the
/// version and forget computed tone shapes.
void incrementDrawingVersion();

// --- the calculation (§5) --------------------------------------------------------

/// A point of the shape: `x + i*y`, y upward.
using Point = std::complex<double>;

/// The contour in `points` equidistant points along its path —
/// the pen moves at constant speed. For this, curves are finely split into line
/// segments. y is flipped (upward). Empty = no path, or fewer than
/// three points requested.
[[nodiscard]] std::vector<Point> sample(const QPainterPath& path, int points = kSamplePoints);

/// The points placed around their centroid and scaled so that the
/// largest excursion in x or y is exactly 1 — for one contour alone: no
/// DC component in the tone, full level.
[[nodiscard]] std::vector<Point> normalized(const std::vector<Point>& points);

/// The Fourier series of a closed path.
struct Series
{
    Point center;               ///< the centroid (coefficient 0): the placement of the contour
    std::vector<Point> plus;   ///< the coefficients 1, 2, …
    std::vector<Point> minus;  ///< the coefficients −1, −2, …

    [[nodiscard]] int harmonics() const { return static_cast<int>(plus.size()); }
};

/// The series for equidistant points of a closed path, up
/// to the harmonic `highest` (no more than the points provide).
[[nodiscard]] Series series(const std::vector<Point>& points, int highest = kHarmonicsMax);

/// How strongly harmonic `k` contributes at the setting `harmonics`
/// (Z4 a, smooth): fully up to `harmonics`, the next one proportionally, none above.
[[nodiscard]] double weight(double harmonics, int k);

/// The point of the shape at position `roundTrip` (0 … 1, one round trip of the pen)
/// with `harmonics` partials. `withCenter` = at its position in the
/// drawing; without it the shape lies around the origin.
[[nodiscard]] Point value(const Series& series, double roundTrip, double harmonics, bool withCenter = false);

/// The shape as a closed path of `points` points, with `harmonics`
/// partials — for the image.
[[nodiscard]] std::vector<Point> outline(const Series& series, double harmonics, int points, bool withCenter = false);

}  // namespace lumi::shape
