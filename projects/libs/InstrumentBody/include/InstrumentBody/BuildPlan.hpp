/**
 * @file BuildPlan.hpp
 * @brief The build plan of an instrument body: materials, plate with outline and
 *        thickness, ribs, bridges, the points where the strings meet the bridge
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S147: BM1 a,
 *        BM2 a, BM3 a, GB1 a, BM5 a)
 *
 * The build plan is the **source** of a body: written by hand or by Claude,
 * in the file `.lvinstbodyplan`. The tool `InstrumentBodyTool`
 * computes the **body** from it (`.lvinstbody`, the modes); the app reads only
 * bodies (BM5 a). Reading and writing the file is done in the app
 * (`loop/KoerperBauplan`); here is only what a build plan is.
 *
 * **Units SI:** metres, kilograms per cubic metre, pascals. **Position:** x to
 * the right, y up, the origin as defined in the build plan — for the Steinway D
 * per RT-0425 the lower left corner of the soundboard (§2.3).
 *
 * **Every part carries its material** (GB1 a): wood with a grain direction
 * (orthotropic) or a material without one (isotropic, e.g. glass). The grain direction
 * applies to the plate; the ribs lie transverse to it, the bridges run freely.
 *
 * **Ribs and bridges** are bars on the plate: a center line, and per point
 * height (above the plate, without it) and width. Like MAESSTRO and Chabassier, the
 * calculation takes them as thicker spots of the plate (BM1 a).
 *
 * Pure C++ without Qt and without any third-party library; no input or output.
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

namespace lumi::body
{

/// The version of the build plan this program writes; it does not read a higher one.
/// 2 (S148, BM6 a): listening points. Version 1 stays readable (without listening points).
/// 3 (S160, HU4 a): the back side (short circuit over the rim). Versions 1 and 2 stay readable (without a back side).
/// 4 (S196, KQ7 a, F-K1 a): holes in the plate, the cavity behind it. Versions 1 to 3 stay readable
/// (without holes, without a cavity).
/// 5 (S197, KQ17 a): openings of the cavity outside the plate (`cavity.openings`). Versions 1 to 4
/// stay readable (without such openings).
/// 6 (S198, KQ18 a): the rim of the plate (`rim`) — clamped, or held in w with a torsion spring.
/// Versions 1 to 5 stay readable (the rim clamped).
/// 7 (S198, KQ20 a): sections of the rim (`rim.sections`) — pieces of the outline with their own translation and
/// torsion spring. Version 6 stays readable (no sections).
/// 8 (S206, KQ31-1 a): how bars on top of each other count (`barOverlap`). Versions 1 to 7 stay readable
/// (only the first bar counts, like the calculation until then).
/// 9 (S210, KQ46 a, KQ49 a): springs at points of the plate (`pointSprings`). Versions 1 to 8 stay readable
/// (no springs).
/// 10 (S215, KQ59 a, KQ61 a, KQ63 a): the air in the cavity as a tube along y (`cavity.kind`, `cavity.tube` with
/// cross-sections and the Q factor of the air along it). Versions 1 to 9 stay readable (one pressure for the whole cavity).
/// 11 (S218, KQ71 a): the openings from their geometry (`cavity.openingModel`, `cavity.surroundings`,
/// `cavity.innerLoss`, `length` per opening) — mass matrix, radiation resistance as a matrix and a measured
/// inner loss instead of end correction and Q factors. Version 10 stays readable (end correction and Q factors).
/// 12 (S304, GZ12 a, RG1 a): the bridge per bridge point (`bridge`, 0 = the main bridge, 1 = the 4' bridge of the
/// harpsichord); a key can have a point on every bridge. Versions 1 to 11 stay readable (all points on bridge 0).
inline constexpr int kBuildPlanVersion = 12;

/// A point of the plane in metres.
struct Point2
{
    double x = 0.0;
    double y = 0.0;

    [[nodiscard]] bool operator==(const Point2&) const = default;
};

enum class MaterialKind : int
{
    Orthotropic = 0,  ///< wood: along the grain (x) and across it (y) differ
    Isotropic,        ///< the same in every direction: glass, acrylic, metal
};

/// A material. With `Isotropic` only `density`, `ex` (E) and `nuxy` (ν) apply;
/// the other quantities follow from them (`completed`).
struct Material
{
    std::string name;  ///< as the parts name it; unique in the build plan
    MaterialKind kind = MaterialKind::Orthotropic;
    double density = 0.0;  ///< kg/m³
    double ex = 0.0;      ///< Pa, along the grain
    double ey = 0.0;      ///< Pa, across the grain in the plane
    double gxy = 0.0;     ///< Pa, in-plane shear
    double gxz = 0.0;     ///< Pa, transverse shear (Reissner-Mindlin)
    double gyz = 0.0;     ///< Pa, transverse shear
    double nuxy = 0.0;    ///< Querzahl
    /// Loss factor η of the material; 0 = not specified (then whatever the
    /// calculation defines for the body applies).
    double lossFactor = 0.0;
    std::string source;  ///< where the values come from

    [[nodiscard]] bool operator==(const Material&) const = default;
};

/// An isotropic material with all quantities: G = E / (2 (1 + ν)).
[[nodiscard]] inline Material completed(Material m)
{
    if (m.kind != MaterialKind::Isotropic) return m;
    m.ey = m.ex;
    m.gxy = m.ex / (2.0 * (1.0 + m.nuxy));
    m.gxz = m.gxy;
    m.gyz = m.gxy;
    return m;
}

/// Values on a uniform grid, row by row (x inner, y outer).
/// NaN = no value at this position (outside the outline).
struct Grid
{
    Point2 originPoint;       ///< the center of cell (0, 0)
    double step = 0.0;  ///< m
    int nx = 0;
    int ny = 0;
    std::vector<double> values;  ///< nx·ny values

    [[nodiscard]] bool isEmpty() const { return nx <= 0 || ny <= 0 || values.empty(); }
    [[nodiscard]] double on(int i, int j) const { return values[static_cast<std::size_t>(j) * nx + i]; }

    /// The value at `p`, bilinear between the four neighbors; if one is missing (NaN),
    /// only the present ones count. NaN = no neighbor has a value or `p`
    /// lies more than one cell outside.
    [[nodiscard]] double valueAt(Point2 p) const
    {
        if (isEmpty() || step <= 0.0) return std::numeric_limits<double>::quiet_NaN();
        const double fx = (p.x - originPoint.x) / step;
        const double fy = (p.y - originPoint.y) / step;
        if (fx < -1.0 || fy < -1.0 || fx > nx || fy > ny) return std::numeric_limits<double>::quiet_NaN();
        const int i0 = static_cast<int>(std::floor(fx));
        const int j0 = static_cast<int>(std::floor(fy));
        const double tx = fx - i0;
        const double ty = fy - j0;
        double sum = 0.0;
        double weights = 0.0;
        for (int dj = 0; dj <= 1; ++dj)
        {
            for (int di = 0; di <= 1; ++di)
            {
                const int i = std::clamp(i0 + di, 0, nx - 1);
                const int j = std::clamp(j0 + dj, 0, ny - 1);
                const double w = (di ? tx : 1.0 - tx) * (dj ? ty : 1.0 - ty);
                const double v = on(i, j);
                if (std::isnan(v) || w <= 0.0) continue;
                sum += w * v;
                weights += w;
            }
        }
        return weights > 0.0 ? sum / weights : std::numeric_limits<double>::quiet_NaN();
    }

    [[nodiscard]] bool operator==(const Grid& o) const
    {
        // NaN never equals NaN — for comparing the file, "both empty" counts
        if (!(originPoint == o.originPoint) || step != o.step || nx != o.nx || ny != o.ny) return false;
        if (values.size() != o.values.size()) return false;
        for (std::size_t k = 0; k < values.size(); ++k)
        {
            if (std::isnan(values[k]) && std::isnan(o.values[k])) continue;
            if (values[k] != o.values[k]) return false;
        }
        return true;
    }
};

/// The plate: outline, material, grain direction, thickness.
struct Plate
{
    std::string material;
    /// Angle of the grain against the x axis, degrees, counterclockwise.
    double grainAngleDegrees = 0.0;
    /// Closed outline (the first point is not repeated).
    std::vector<Point2> outline;
    /// Thickness in m where the grid has no value (or everywhere without a grid).
    double thickness = 0.0;
    Grid thicknessGrid;  ///< empty = `thickness` everywhere
    /// Holes (since version 4, KQ7 a): one closed inner outline per hole (the first point is
    /// not repeated), entirely within the outline, none touches another. There is no plate in the hole:
    /// the mesh leaves it out, its rim is free, it does not radiate and weighs nothing. Bars end
    /// at the rim of the hole.
    std::vector<std::vector<Point2>> holes;

    /// The thickness at `p` in m.
    [[nodiscard]] double thicknessAt(Point2 p) const
    {
        const double v = thicknessGrid.valueAt(p);
        return std::isnan(v) ? thickness : v;
    }

    [[nodiscard]] bool operator==(const Plate&) const = default;
};

/// A bar on the plate: rib or bridge.
struct Rib
{
    std::string name;
    std::string material;
    std::vector<Point2> line;   ///< the center line, at least two points
    std::vector<double> height;   ///< m, per point of the line, above the plate
    std::vector<double> width;  ///< m, per point of the line

    [[nodiscard]] bool operator==(const Rib&) const = default;
};

/// Where the strings of a key meet the bridge.
struct BridgePoint
{
    int key = 0;  ///< MIDI number (A0 = 21 … C8 = 108)
    Point2 place;
    std::string source;  ///< e.g. "RT-0425 appendix A" or "extended"
    int bridge = 0;        ///< on which bridge (position in `BuildPlan::bridges`): 0 the main bridge, 1 the 4' bridge
                           ///< (GZ12 a)

    [[nodiscard]] bool operator==(const BridgePoint&) const = default;
};

/// A place where the body is heard (BM6 a): per listening point the body carries one
/// radiation weight per mode — the outputs per KB1 a.
struct ListeningPoint
{
    std::string name;  ///< unique in the build plan, e.g. "left"
    Point2 place;        ///< m, in the reference frame of the soundboard
    double height = 0.0;  ///< m, z above the mid-surface of the plate (the plane in which the calculation takes it)
    std::string source;  ///< how the position was determined

    [[nodiscard]] bool operator==(const ListeningPoint&) const = default;
};

/// The back side of the plate in the Rayleigh integral (HU4 a, S160): without a baffle the
/// underside radiates too, with reversed sign, and reaches the listening point via the nearest rim point —
/// in the plate to the rim, down the rim depth and up again, then to the listening point. At low
/// frequencies it cancels the distant parts of the front side (acoustic short circuit); above
/// `shadowHz` it is shadowed with 1/(1 + j f/shadowHz) (diffraction over the rim).
/// `rimDepth` 0 = no back side, like the plate in the baffle (BM6 a).
struct BackSide
{
    double rimDepth = 0.0;   ///< m, depth of the rim (the side wall) below the plate; 0 = off
    double shadowHz = 0.0;  ///< Hz, from here on the back side falls off first-order; 0 = no shadow
    std::string source;       ///< how the values were determined

    [[nodiscard]] bool on() const { return rimDepth > 0.0; }
    [[nodiscard]] bool operator==(const BackSide&) const = default;
};

/// An opening of the cavity that does not lie in the plate (since version 5; KQ17 a, S197) — e.g. the
/// openings in the shell of a harp. It is not cut out of the plate; its air passes to the outside like that
/// of a hole in the plate.
struct Opening
{
    Point2 place;             ///< position in the plane of the plate, m
    double height = 0.0;     ///< m above the plate (as for the listening point); negative = behind the plate
    double area = 0.0;   ///< m²
    double lip = 0.0;     ///< m: length of the opening through the wall (without end correction)
    std::string source;
    /// m: extent along y (since version 11, KQ71 a); the opening is then a rectangle `length` × `area` /
    /// `length` (transverse). 0 = not specified (the model `Geometry` needs it; in the tube the pressure at its place
    /// then applies).
    double length = 0.0;

    [[nodiscard]] bool operator==(const Opening&) const = default;
};

/// How the air in the openings is computed (since version 11; KQ71 a, S218).
enum class OpeningModel : int
{
    /// per hole and opening its own mass with `Cavity::mouthOpening`, loss by shares with `Cavity::qFactor`
    /// and `Tube::qFactor` (KQ63 a) — as up to version 10
    MouthOpening = 0,
    /// the openings as pistons from their geometry: the co-moving air outside as a matrix (they load each
    /// other), the radiation resistance as a matrix, plus `Cavity::inner` (harp report §24.2, §25.6; probe
    /// `proben/2026-11-23_S218_harfe_matrix_koerper.py`). Only in the tube and only with openings outside the plate.
    Geometry,
};

/// Where the openings radiate to, in the model `Geometry` (since version 11; KQ71 a).
enum class OpeningEnvironment : int
{
    Wall = 0,  ///< pistons in a large wall (the box itself; Bell 1988: Helmholtz free 187, in sand 190 Hz)
    Free,      ///< pistons in free space (without a baffle)
};

/// A measured Q factor (since version 11).
struct QFactorPoint
{
    double hz = 0.0;
    double q = 0.0;

    [[nodiscard]] bool operator==(const QFactorPoint&) const = default;
};

/// The inner loss of the air (friction, heat, compliant walls) in the model `Geometry` (since version 11; KQ71 a):
/// measured Q factors of the air modes with only the openings `open` (indices into `Cavity::openings`) open. The
/// calculation subtracts the radiation of these openings in the model from that; the rest (1/Q, linear over f, held
/// at the ends) is carried by every mode with its share of the air.
struct InnerLoss
{
    std::vector<int> open;
    std::vector<QFactorPoint> points;  ///< ascending by f
    std::string source;

    [[nodiscard]] bool operator==(const InnerLoss&) const = default;
};

/// How the air in the cavity is computed (since version 10; KQ59 a, S215).
enum class CavityKind : int
{
    SinglePressure = 0,  ///< one pressure for the whole cavity (Helmholtz) — as up to version 9
    Tube,          ///< the pressure along y as in a tube with varying cross-section, both ends closed
};

/// A cross-section of the tube at position y (since version 10; KQ61 a).
struct CrossSection
{
    double y = 0.0;        ///< m, in the reference frame of the plate
    double area = 0.0;  ///< m²

    [[nodiscard]] bool operator==(const CrossSection&) const = default;
};

/// The air of the cavity as a tube along y (since version 10; KQ59 a, KQ61 a, KQ63 a, S215). Linear between two
/// cross-sections; the tube reaches from the first to the last one, both ends are closed. The integral of the area
/// over y is the volume of the cavity (to within 1 %). A tube knows no transverse modes: it is valid as long as the
/// wavelength is large compared to the width.
struct Tube
{
    std::vector<CrossSection> crossSections;  ///< ascending by y, at least two
    /// Q factor of the air along the tube (friction and heat at the walls): its share of a mode's loss factor is
    /// share of the kinetic energy of the air along the tube / Q factor (KQ63 a); the air in the openings carries
    /// `Cavity::qFactor`.
    double qFactor = 30.0;
    std::string source;  ///< how the values were determined

    [[nodiscard]] bool operator==(const Tube&) const = default;

    /// The volume from the cross-sections (trapezoid).
    [[nodiscard]] double volumeM3() const
    {
        double v = 0.0;
        for (std::size_t k = 1; k < crossSections.size(); ++k)
            v += 0.5 * (crossSections[k].area + crossSections[k - 1].area) * (crossSections[k].y - crossSections[k - 1].y);
        return v;
    }

    /// The area at position y (linear; before the first and after the last cross-section the area of that one).
    [[nodiscard]] double areaAt(double y) const
    {
        if (crossSections.empty()) return 0.0;
        if (y <= crossSections.front().y) return crossSections.front().area;
        for (std::size_t k = 1; k < crossSections.size(); ++k)
        {
            if (y <= crossSections[k].y)
            {
                const CrossSection& a = crossSections[k - 1];
                const CrossSection& b = crossSections[k];
                const double t = (y - a.y) / (b.y - a.y);
                return a.area + t * (b.area - a.area);
            }
        }
        return crossSections.back().area;
    }
};

/// The cavity behind the plate (since version 4; F-K1 a, KQ8 a, S196): the air in the box or in
/// the shell that passes to the outside through the holes of the plate and through the `openings` (since version 5).
/// `volumeM3` 0 = none — then the plate alone is computed as up to version 3. The calculation is in
/// `AirCavity.hpp`.
struct Cavity
{
    double volumeM3 = 0.0;   ///< m³; 0 = off
    /// End correction per hole in radii of the circle of equal area, inside and outside together
    /// (a hole in a thin large wall: 2 · 8/(3π) ≈ 1.7).
    double mouthOpening = 1.7;
    /// Q factor of the air in the holes and openings (loss through friction and radiation): its share of a
    /// mode's loss factor is share of the kinetic energy in this air / Q factor.
    double qFactor = 30.0;
    std::string source;     ///< how the values were determined
    /// Openings outside the plate (since version 5, KQ17 a); the same end correction as the holes.
    std::vector<Opening> openings;
    /// since version 10 (KQ59 a); default one pressure as up to version 9
    CavityKind kind = CavityKind::SinglePressure;
    Tube tube;  ///< since version 10; applies only with `art` tube
    /// since version 11 (KQ71 a); default the end correction as up to version 10. With `Geometry`,
    /// `mouthOpening`, `qFactor` and `tube.qFactor` do not apply.
    OpeningModel model = OpeningModel::MouthOpening;
    OpeningEnvironment environment = OpeningEnvironment::Wall;  ///< since version 11; applies only with `Geometry`
    InnerLoss inner;                                  ///< since version 11; applies only with `Geometry`

    [[nodiscard]] bool on() const { return volumeM3 > 0.0; }
    [[nodiscard]] bool asTube() const { return on() && kind == CavityKind::Tube; }
    [[nodiscard]] bool fromGeometry() const { return asTube() && model == OpeningModel::Geometry; }
    [[nodiscard]] bool operator==(const Cavity&) const = default;
};

/// The modal damping α(f) = a f² + b f + c in 1/s, f in Hz (RT-0425 eq. 1, read as a polynomial in f —
/// finding S148). Since HU4-1 a (S160) an input of the build plan: the Steinway D carries c = 4.5 1/s so that the
/// lowest modes reach the 1–3 % measured on soundboards (Ege, Boutillon & Rebillat 2013, mean
/// 2.3 %) — RT-0425 with c = 0 gives 1.1 % there. For a material with its own loss factor (> 0)
/// its value applies instead of the law (DM1 a, `lossFactorFromShares`).
struct Damping
{
    double a = 2.0e-5;
    double b = 0.07;
    double c = 0.0;
    std::string source;  ///< how the values were determined

    [[nodiscard]] double alpha(double frequencyHz) const { return a * frequencyHz * frequencyHz + b * frequencyHz + c; }
    /// Loss factor η = α / (2π f).
    [[nodiscard]] double lossFactor(double frequencyHz) const
    {
        return frequencyHz > 0.0 ? alpha(frequencyHz) / (2.0 * std::numbers::pi * frequencyHz) : 0.0;
    }

    [[nodiscard]] bool operator==(const Damping&) const = default;
};

/// The outer rim of the plate (since version 6; KQ18 a, S198). `Clamped`: w and both rotations
/// held — as up to version 5. `Elastic`: w held, the rotation about the rim line is resisted by a
/// spring `torsionSpring` in N (= N m/rad per m of rim), one value for the whole rim; 0 = the rim only
/// supported. This is how a soundboard sits between ledges on a compliant shell (harp:
/// Bell 1988 fig. 2.6). The rim of a hole is always free.
///
/// `sections` (since version 7; KQ20 a): pieces of the outline with their own support. In a section the
/// displacement is not held; it is resisted by the `translationSpring`, the rotation about the rim line by the
/// `torsionSpring` (both 0 = the piece is free). The rest of the rim carries `support`. A node where a
/// section meets the remaining rim is held like the remaining rim.
struct RimSection
{
    std::string name;
    /// edges of the outline, both inclusive: edge k runs from point k to point k + 1 (the last one
    /// back to point 0)
    int edgeFrom = 0, edgeTo = 0;
    double translationSpring = 0.0;   ///< N/m² (= N/m per m of rim), against w
    double torsionSpring = 0.0;  ///< N (= N m/rad per m of rim), against the rotation about the rim line
    std::string source;

    [[nodiscard]] bool operator==(const RimSection&) const = default;
};

struct Rim
{
    enum class Support : int
    {
        Clamped = 0,
        Elastic,
    };
    Support support = Support::Clamped;
    double torsionSpring = 0.0;  ///< N; only with `Elastic`
    std::string source;      ///< how the value was determined
    std::vector<RimSection> sections;  ///< since version 7; empty = the whole rim carries `support`

    [[nodiscard]] bool isElastic() const { return support == Support::Elastic; }
    [[nodiscard]] bool operator==(const Rim&) const = default;
};

/// How bars count that lie on top of each other at a point (since version 8; KQ31-1 a, S206). The
/// order is that of the build plan: first the bridges, then the ribs, each in their sequence.
/// `OnlyFirst`: only the first bar counts at the point (the bridge takes precedence) — the calculation up to version 7;
/// another bar there is hidden, its height is missing from the stiffness and mass of the calculation.
/// `Add`: the heights of all bars at the point add up; material and grain direction are those
/// of the first one (this is how cover strip and string rib of the harp lie on the same line on both sides of the
/// soundboard).
enum class RibStacking : int
{
    OnlyFirst = 0,
    Add,
};

/// A spring at a point of the plate against its displacement w (since version 9; KQ46 a, S210) — e.g. the
/// longitudinal stiffness of a string at its eyelet (harp: the body is the strung harp). The spring holds the
/// point against fixed ground; it has no mass. `lossFactor` (KQ49 a): the share of a mode's strain energy
/// that sits in the spring carries this loss factor instead of that of the plate; 0 = without loss.
struct PointSpring
{
    Point2 place;                  ///< m, within the outline and in no hole
    double stiffness = 0.0;         ///< N/m
    double lossFactor = 0.0;  ///< η of the spring; 0 = without loss
    std::string source;          ///< how the values were determined

    [[nodiscard]] bool operator==(const PointSpring&) const = default;
};

struct BuildPlan
{
    std::string title;
    std::string description;
    std::string source;
    std::vector<Material> materials;
    Plate plate;
    std::vector<Rib> ribs;
    std::vector<Rib> bridges;
    std::vector<BridgePoint> bridgePoints;  ///< bridge by bridge, within each ascending by key
    std::vector<ListeningPoint> listeningPoints;      ///< since version 2; empty = none
    BackSide backSide;              ///< since version 3; default off (baffle)
    Damping damping;                ///< since version 3; default RT-0425 eq. 1 (c = 0)
    Cavity cavity;                  ///< since version 4; default off (the plate alone)
    Rim rim;                          ///< since version 6; default clamped
    /// since version 8; default only the first one (as up to version 7)
    RibStacking ribStacking = RibStacking::OnlyFirst;
    std::vector<PointSpring> pointSprings;  ///< since version 9; empty = none

    [[nodiscard]] bool operator==(const BuildPlan&) const = default;
};

/// The nearest point of the closed outline to `p` and its distance (on the edges of the polygon).
struct RimPoint
{
    Point2 point;
    double distance = 0.0;
};

/// The edge of the closed outline nearest to `p` (edge k: point k → k + 1); −1 without an outline.
[[nodiscard]] inline int nearestOutlineEdge(const std::vector<Point2>& outline, Point2 p)
{
    int best = -1;
    double distance = std::numeric_limits<double>::infinity();
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        const double t = length2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length2, 0.0, 1.0) : 0.0;
        const double d = std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
        if (d < distance)
        {
            distance = d;
            best = static_cast<int>(k);
        }
    }
    return best;
}

/// The section of the rim that the edge `edge` of the outline belongs to; nullptr = none.
[[nodiscard]] inline const RimSection* sectionOfEdge(const Rim& rim, int edge)
{
    for (const RimSection& a : rim.sections)
        if (edge >= a.edgeFrom && edge <= a.edgeTo) return &a;
    return nullptr;
}

[[nodiscard]] inline RimPoint nearestRimPoint(const std::vector<Point2>& outline, Point2 p)
{
    RimPoint best{p, std::numeric_limits<double>::infinity()};
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        double t = length2 > 0.0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / length2 : 0.0;
        t = std::clamp(t, 0.0, 1.0);
        const Point2 q{a.x + t * dx, a.y + t * dy};
        const double d = std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
        if (d < best.distance) best = {q, d};
    }
    return best;
}

// --- Geometry --------------------------------------------------------------------

/// The material of this name; nullptr = does not exist.
[[nodiscard]] inline const Material* findMaterial(const BuildPlan& plan, const std::string& name)
{
    for (const Material& m : plan.materials)
    {
        if (m.name == name) return &m;
    }
    return nullptr;
}

/// The area of a closed outline (Gauss's shoelace formula), always positive.
[[nodiscard]] inline double area(const std::vector<Point2>& outline)
{
    double doubled = 0.0;
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        doubled += a.x * b.y - b.x * a.y;
    }
    return std::abs(doubled) / 2.0;
}

/// Does `p` lie within the closed outline? (even-odd rule)
[[nodiscard]] inline bool inner(const std::vector<Point2>& outline, Point2 p)
{
    bool inside = false;
    const std::size_t n = outline.size();
    for (std::size_t k = 0, l = n - 1; k < n; l = k++)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[l];
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
    }
    return inside;
}

/// Does `p` lie in one of the holes?
[[nodiscard]] inline bool inHole(const std::vector<std::vector<Point2>>& holes, Point2 p)
{
    for (const auto& hole : holes)
    {
        if (inner(hole, p)) return true;
    }
    return false;
}

/// The area of the plate in m²: the outline without the holes.
[[nodiscard]] inline double area(const Plate& plate)
{
    double f = area(plate.outline);
    for (const auto& hole : plate.holes) f -= area(hole);
    return f;
}

/// Do the line segments a–b and c–d intersect (even in just one end point)?
[[nodiscard]] inline bool intersect(Point2 a, Point2 b, Point2 c, Point2 d)
{
    const auto side = [](Point2 p, Point2 q, Point2 r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
    const double s1 = side(a, b, c), s2 = side(a, b, d), s3 = side(c, d, a), s4 = side(c, d, b);
    if (((s1 > 0.0 && s2 < 0.0) || (s1 < 0.0 && s2 > 0.0)) && ((s3 > 0.0 && s4 < 0.0) || (s3 < 0.0 && s4 > 0.0))) return true;
    const auto between = [](Point2 p, Point2 q, Point2 r) {
        return std::min(p.x, q.x) <= r.x && r.x <= std::max(p.x, q.x) && std::min(p.y, q.y) <= r.y && r.y <= std::max(p.y, q.y);
    };
    return (s1 == 0.0 && between(a, b, c)) || (s2 == 0.0 && between(a, b, d)) || (s3 == 0.0 && between(c, d, a)) ||
           (s4 == 0.0 && between(c, d, b));
}

/// Do two closed outlines intersect or touch at their edges?
[[nodiscard]] inline bool edgesIntersect(const std::vector<Point2>& u, const std::vector<Point2>& v)
{
    for (std::size_t k = 0; k < u.size(); ++k)
    {
        for (std::size_t l = 0; l < v.size(); ++l)
        {
            if (intersect(u[k], u[(k + 1) % u.size()], v[l], v[(l + 1) % v.size()])) return true;
        }
    }
    return false;
}

/// The shortest distance from `p` to a polyline, in m; infinite for an empty polyline.
[[nodiscard]] inline double distanceToLine(Point2 p, const std::vector<Point2>& line)
{
    double best = std::numeric_limits<double>::infinity();
    if (line.size() == 1) return std::hypot(p.x - line[0].x, p.y - line[0].y);
    for (std::size_t k = 0; k + 1 < line.size(); ++k)
    {
        const Point2& a = line[k];
        const Point2& b = line[k + 1];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        const double t = length2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length2, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy)));
    }
    return best;
}

/// The length of a polyline in m.
[[nodiscard]] inline double length(const std::vector<Point2>& line)
{
    double sum = 0.0;
    for (std::size_t k = 0; k + 1 < line.size(); ++k) sum += std::hypot(line[k + 1].x - line[k].x, line[k + 1].y - line[k].y);
    return sum;
}

/// The mass of a bar in kg: per piece, length times mean cross-section times density.
[[nodiscard]] inline double mass(const Rib& rib, double density)
{
    double sum = 0.0;
    for (std::size_t k = 0; k + 1 < rib.line.size(); ++k)
    {
        const double l = std::hypot(rib.line[k + 1].x - rib.line[k].x, rib.line[k + 1].y - rib.line[k].y);
        const double q0 = rib.height[k] * rib.width[k];
        const double q1 = rib.height[k + 1] * rib.width[k + 1];
        sum += l * (q0 + q1) / 2.0;
    }
    return sum * density;
}

/// The mass of the plate in kg: the thickness summed over the outline on a grid of `step`
/// metres.
[[nodiscard]] inline double plateMass(const BuildPlan& plan, double step = 0.005)
{
    const Material* m = findMaterial(plan, plan.plate.material);
    if (!m || plan.plate.outline.size() < 3 || step <= 0.0) return 0.0;
    double xmin = plan.plate.outline[0].x, xmax = xmin, ymin = plan.plate.outline[0].y, ymax = ymin;
    for (const Point2& p : plan.plate.outline)
    {
        xmin = std::min(xmin, p.x);
        xmax = std::max(xmax, p.x);
        ymin = std::min(ymin, p.y);
        ymax = std::max(ymax, p.y);
    }
    double volumeM3 = 0.0;
    for (double y = ymin + step / 2.0; y < ymax; y += step)
    {
        for (double x = xmin + step / 2.0; x < xmax; x += step)
        {
            if (inner(plan.plate.outline, {x, y}) && !inHole(plan.plate.holes, {x, y}))
                volumeM3 += plan.plate.thicknessAt({x, y}) * step * step;
        }
    }
    return volumeM3 * m->density;
}

/// The mass of the whole soundboard in kg: plate, ribs, bridges.
[[nodiscard]] inline double mass(const BuildPlan& plan)
{
    double sum = plateMass(plan);
    for (const auto* ribList : {&plan.ribs, &plan.bridges})
    {
        for (const Rib& l : *ribList)
        {
            if (const Material* m = findMaterial(plan, l.material)) sum += mass(l, m->density);
        }
    }
    return sum;
}

/// What is wrong with a build plan, one sentence per finding; empty = in order.
/// Checked: materials unique and with positive values, every named
/// material present, outline with at least three points and an area, thickness
/// positive, per bar at least two points and as many heights and widths
/// as points (all positive), bridge points ascending by key and every key once,
/// listening points with a unique name and above the plate; holes with an area, entirely within the outline, none
/// touches another, no bridge point in a hole.
[[nodiscard]] inline std::vector<std::string> check(const BuildPlan& plan)
{
    std::vector<std::string> findings;
    for (std::size_t k = 0; k < plan.materials.size(); ++k)
    {
        const Material m = completed(plan.materials[k]);
        if (m.name.empty()) findings.push_back("material without name");
        for (std::size_t l = k + 1; l < plan.materials.size(); ++l)
        {
            if (plan.materials[l].name == m.name) findings.push_back("material '" + m.name + "' twice");
        }
        if (m.density <= 0.0 || m.ex <= 0.0 || m.ey <= 0.0 || m.gxy <= 0.0 || m.gxz <= 0.0 || m.gyz <= 0.0)
            findings.push_back("material '" + m.name + "': density and moduli must be positive");
        // isotropic: 0 ≤ ν < 0.5; orthotropic in the plane: 1 − ν_xy·ν_yx > 0 with ν_yx = ν_xy·Ey/Ex
        const bool nuGood = m.kind == MaterialKind::Isotropic
                               ? m.nuxy >= 0.0 && m.nuxy < 0.5
                               : m.nuxy >= 0.0 && m.ex > 0.0 && m.nuxy * m.nuxy * m.ey / m.ex < 1.0;
        if (!nuGood) findings.push_back("material '" + m.name + "': poisson ratio out of range");
        if (m.lossFactor < 0.0) findings.push_back("material '" + m.name + "': loss factor negative");
    }
    if (!findMaterial(plan, plan.plate.material)) findings.push_back("plate: material '" + plan.plate.material + "' unknown");
    if (plan.plate.outline.size() < 3 || area(plan.plate.outline) <= 0.0) findings.push_back("plate: outline needs three points and an area");
    if (plan.plate.thickness <= 0.0) findings.push_back("plate: thickness must be positive");
    const Grid& r = plan.plate.thicknessGrid;
    if (!r.isEmpty() && (r.step <= 0.0 || r.values.size() != static_cast<std::size_t>(r.nx) * r.ny))
        findings.push_back("plate: thickness grid has the wrong size");
    for (const double v : r.values)
    {
        if (!std::isnan(v) && v <= 0.0)
        {
            findings.push_back("plate: thickness grid has a value that is not positive");
            break;
        }
    }
    for (std::size_t k = 0; k < plan.plate.holes.size(); ++k)
    {
        const auto& hole = plan.plate.holes[k];
        const std::string who = "plate: hole " + std::to_string(k + 1);
        if (hole.size() < 3 || area(hole) <= 0.0)
        {
            findings.push_back(who + " needs three points and an area");
            continue;
        }
        bool inside = !edgesIntersect(hole, plan.plate.outline);
        for (const Point2& p : hole) inside = inside && inner(plan.plate.outline, p);
        if (!inside) findings.push_back(who + " must lie inside the outline");
        for (std::size_t l = k + 1; l < plan.plate.holes.size(); ++l)
        {
            const auto& otherOne = plan.plate.holes[l];
            if (otherOne.size() < 3) continue;
            if (edgesIntersect(hole, otherOne) || inner(otherOne, hole[0]) || inner(hole, otherOne[0]))
                findings.push_back(who + " touches hole " + std::to_string(l + 1));
        }
    }
    for (const BridgePoint& s : plan.bridgePoints)
    {
        if (inHole(plan.plate.holes, s.place))
        {
            findings.push_back("bridge points: key " + std::to_string(s.key) + " lies in a hole");
            break;
        }
    }
    const auto checkRibs = [&](const std::vector<Rib>& ribList, const std::string& kind) {
        for (const Rib& l : ribList)
        {
            const std::string who = kind + " '" + l.name + "'";
            if (!findMaterial(plan, l.material)) findings.push_back(who + ": material '" + l.material + "' unknown");
            if (l.line.size() < 2) findings.push_back(who + ": line needs two points");
            if (l.height.size() != l.line.size() || l.width.size() != l.line.size())
            {
                findings.push_back(who + ": height and width need one value per point");
                continue;
            }
            for (std::size_t k = 0; k < l.line.size(); ++k)
            {
                if (l.height[k] < 0.0 || l.width[k] <= 0.0)
                {
                    findings.push_back(who + ": height must not be negative, width must be positive");
                    break;
                }
            }
        }
    };
    checkRibs(plan.ribs, "rib");
    checkRibs(plan.bridges, "bridge");
    for (std::size_t k = 1; k < plan.bridgePoints.size(); ++k)
    {
        const BridgePoint &before = plan.bridgePoints[k - 1], &present = plan.bridgePoints[k];
        if (present.bridge < before.bridge || (present.bridge == before.bridge && present.key <= before.key))
        {
            findings.push_back("bridge points: bridge by bridge, keys must ascend, each once");
            break;
        }
    }
    for (const BridgePoint& s : plan.bridgePoints)
        if (s.bridge < 0 || (s.bridge > 0 && static_cast<std::size_t>(s.bridge) >= plan.bridges.size()))
        {
            findings.push_back("bridge points: key " + std::to_string(s.key) + " lies on bridge " + std::to_string(s.bridge) + ", which is missing");
            break;
        }
    for (std::size_t k = 0; k < plan.listeningPoints.size(); ++k)
    {
        const ListeningPoint& h = plan.listeningPoints[k];
        if (h.name.empty()) findings.push_back("listening point without name");
        for (std::size_t l = k + 1; l < plan.listeningPoints.size(); ++l)
        {
            if (plan.listeningPoints[l].name == h.name) findings.push_back("listening point '" + h.name + "' twice");
        }
        // on the plate or below it there is no Rayleigh integral (half-space above the plate)
        if (!(h.height > 0.0)) findings.push_back("listening point '" + h.name + "': must lie above the plate");
    }
    if (plan.backSide.rimDepth < 0.0) findings.push_back("backside: rim depth must not be negative");
    if (plan.backSide.shadowHz < 0.0) findings.push_back("backside: shadow frequency must not be negative");
    if (plan.damping.a < 0.0 || plan.damping.b < 0.0 || plan.damping.c < 0.0)
        findings.push_back("damping: a, b and c must not be negative");
    if (plan.cavity.volumeM3 < 0.0) findings.push_back("cavity: volume must not be negative");
    if (plan.cavity.mouthOpening < 0.0) findings.push_back("cavity: end correction must not be negative");
    if (!(plan.cavity.qFactor > 0.0)) findings.push_back("cavity: quality factor must be positive");
    for (const Opening& o : plan.cavity.openings)
    {
        if (!(o.area > 0.0)) findings.push_back("cavity: the area of an opening must be positive");
        if (o.lip < 0.0) findings.push_back("cavity: the lip length of an opening must not be negative");
    }
    if (!plan.cavity.on() && !plan.cavity.openings.empty()) findings.push_back("cavity: openings need a volume");
    if (plan.cavity.kind == CavityKind::Tube)
    {
        // KQ59 a, KQ61 a: the tube along y
        const Tube& r = plan.cavity.tube;
        if (!plan.cavity.on()) findings.push_back("cavity: a tube needs a volume");
        if (!(r.qFactor > 0.0)) findings.push_back("cavity tube: quality factor must be positive");
        if (r.crossSections.size() < 2) findings.push_back("cavity tube: needs two sections");
        bool good = true;
        for (std::size_t k = 0; k < r.crossSections.size(); ++k)
        {
            if (!(r.crossSections[k].area > 0.0)) good = false;
            if (k > 0 && !(r.crossSections[k].y > r.crossSections[k - 1].y)) good = false;
        }
        if (!good) findings.push_back("cavity tube: sections need ascending y and a positive area");
        else if (r.crossSections.size() >= 2 && plan.cavity.on() && std::abs(r.volumeM3() / plan.cavity.volumeM3 - 1.0) > 0.01)
            findings.push_back("cavity tube: the sections must hold the volume of the cavity (within 1 %)");
        if (good && r.crossSections.size() >= 2)
        {
            const double from = r.crossSections.front().y, to = r.crossSections.back().y;
            for (const Opening& o : plan.cavity.openings)
                if (o.place.y < from || o.place.y > to) findings.push_back("cavity tube: an opening lies outside the tube");
        }
    }
    for (const Opening& o : plan.cavity.openings)
        if (o.length < 0.0) findings.push_back("cavity: the length of an opening must not be negative");
    if (plan.cavity.model == OpeningModel::Geometry)
    {
        // KQ71 a: pistons from the geometry — only in the tube, only openings outside the plate, each with a length
        const Cavity& h = plan.cavity;
        if (h.kind != CavityKind::Tube) findings.push_back("cavity: the opening model 'geometry' needs a tube");
        if (!plan.plate.holes.empty()) findings.push_back("cavity: the opening model 'geometry' takes no holes in the plate");
        if (h.openings.empty()) findings.push_back("cavity: the opening model 'geometry' needs openings");
        for (const Opening& o : h.openings)
            if (!(o.length > 0.0)) findings.push_back("cavity: the opening model 'geometry' needs the length of each opening");
        const InnerLoss& v = h.inner;
        if (v.open.empty() || v.points.empty()) findings.push_back("cavity inner loss: needs open openings and measured points");
        for (const int i : v.open)
            if (i < 0 || i >= static_cast<int>(h.openings.size())) findings.push_back("cavity inner loss: an open opening does not exist");
        for (std::size_t k = 0; k < v.points.size(); ++k)
            if (!(v.points[k].hz > 0.0 && v.points[k].q > 0.0) || (k > 0 && !(v.points[k].hz > v.points[k - 1].hz)))
                findings.push_back("cavity inner loss: points need ascending frequency and a positive Q");
    }
    if (plan.rim.torsionSpring < 0.0) findings.push_back("rim: rotational stiffness must not be negative");
    if (!plan.rim.isElastic() && plan.rim.torsionSpring != 0.0) findings.push_back("rim: a rotational stiffness needs the support 'elastic'");
    {
        const int edges = static_cast<int>(plan.plate.outline.size());
        std::vector<char> occupied(static_cast<std::size_t>(std::max(edges, 0)), 0);
        for (const RimSection& a : plan.rim.sections)
        {
            const std::string who = "rim section '" + a.name + "': ";
            if (a.translationSpring < 0.0 || a.torsionSpring < 0.0) findings.push_back(who + "stiffness must not be negative");
            if (a.edgeFrom < 0 || a.edgeTo < a.edgeFrom || a.edgeTo >= edges)
            {
                findings.push_back(who + "edges outside the outline");
                continue;
            }
            for (int k = a.edgeFrom; k <= a.edgeTo; ++k)
            {
                if (occupied[static_cast<std::size_t>(k)]) findings.push_back(who + "overlaps another section");
                occupied[static_cast<std::size_t>(k)] = 1;
            }
        }
        if (edges > 0 && std::all_of(occupied.begin(), occupied.end(), [](char b) { return b != 0; }))
            findings.push_back("rim: the sections must leave a part of the rim held");
    }
    for (std::size_t k = 0; k < plan.pointSprings.size(); ++k)
    {
        const PointSpring& f = plan.pointSprings[k];
        const std::string who = "point spring " + std::to_string(k + 1) + ": ";
        if (!(f.stiffness >= 0.0)) findings.push_back(who + "stiffness must not be negative");
        if (!(f.lossFactor >= 0.0)) findings.push_back(who + "loss factor must not be negative");
        if (plan.plate.outline.size() >= 3 && !inner(plan.plate.outline, f.place)) findings.push_back(who + "must lie inside the outline");
        else if (inHole(plan.plate.holes, f.place)) findings.push_back(who + "lies in a hole");
    }
    return findings;
}

}  // namespace lumi::body
