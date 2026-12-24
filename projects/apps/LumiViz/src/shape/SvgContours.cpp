/**
 * @file SvgContours.cpp
 * @brief Sound from a shape: the contours of an SVG (stage 20b)
 */

#include "shape/SvgContours.hpp"

#include "shape/Contour.hpp"  // kContoursMax

#include <QBrush>
#include <QColor>
#include <QFile>
#include <QList>
#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QSvgRenderer>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lumi::shape
{

namespace
{

/// A subpath shorter than this (in units of the viewBox) is not a contour.
constexpr double kMinLength = 1e-6;

/// A call as it arrived at the paint device — the path already in its place.
struct Drawn
{
    QPainterPath path;
    QColor color;  ///< the fill, without one the stroke; invalid = invisible
};

/// Paints nothing: records what was to be drawn (evidence in test_ShapeEvidence.cpp).
class Writer : public QPaintEngine
{
public:
    Writer() : QPaintEngine(QPaintEngine::AllFeatures) {}

    using QPaintEngine::drawEllipse;
    using QPaintEngine::drawPolygon;
    using QPaintEngine::drawRects;

    bool begin(QPaintDevice*) override { return true; }
    bool end() override { return true; }
    Type type() const override { return QPaintEngine::User; }

    void updateState(const QPaintEngineState& status) override
    {
        const QPaintEngine::DirtyFlags what = status.state();
        if (what.testFlag(QPaintEngine::DirtyTransform)) m_transform = status.transform();
        if (what.testFlag(QPaintEngine::DirtyBrush)) m_brush = status.brush();
        if (what.testFlag(QPaintEngine::DirtyPen)) m_pen = status.pen();
    }

    void drawPath(const QPainterPath& path) override { remember(path); }
    void drawRects(const QRectF* rectangles, int number) override
    {
        for (int i = 0; i < number; ++i)
        {
            QPainterPath path;
            path.addRect(rectangles[i]);
            remember(path);
        }
    }
    void drawEllipse(const QRectF& frame) override
    {
        QPainterPath path;
        path.addEllipse(frame);
        remember(path);
    }
    void drawPolygon(const QPointF* points, int number, PolygonDrawMode mode) override
    {
        QPainterPath path;
        path.addPolygon(QPolygonF(QList<QPointF>(points, points + number)));
        if (mode != QPaintEngine::PolylineMode) path.closeSubpath();
        remember(path);
    }
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) override {}

    std::vector<Drawn> all;

private:
    void remember(const QPainterPath& path)
    {
        Drawn entry;
        entry.path = m_transform.map(path);
        // the fill if it is visible — otherwise the stroke (a line without fill)
        if (m_brush.style() != Qt::NoBrush && m_brush.color().alpha() > 0)
            entry.color = m_brush.color();
        else if (m_pen.style() != Qt::NoPen && m_pen.color().alpha() > 0)
            entry.color = m_pen.color();
        all.push_back(std::move(entry));
    }

    QTransform m_transform;
    QBrush m_brush{Qt::NoBrush};
    QPen m_pen{Qt::NoPen};
};

class Device : public QPaintDevice
{
public:
    explicit Device(QSize size) : m_size(size) {}
    QPaintEngine* paintEngine() const override { return &writer; }
    mutable Writer writer;

protected:
    int metric(PaintDeviceMetric mass) const override
    {
        switch (mass)
        {
            case PdmWidth: return m_size.width();
            case PdmHeight: return m_size.height();
            case PdmWidthMM: return std::max(1, m_size.width() * 254 / 960);
            case PdmHeightMM: return std::max(1, m_size.height() * 254 / 960);
            case PdmNumColors: return 16777216;
            case PdmDepth: return 32;
            case PdmDpiX:
            case PdmDpiY:
            case PdmPhysicalDpiX:
            case PdmPhysicalDpiY: return 96;
            case PdmDevicePixelRatio: return 1;
            case PdmDevicePixelRatioScaled: return static_cast<int>(QPaintDevice::devicePixelRatioFScale());
            default: return 0;
        }
    }

private:
    QSize m_size;
};

/// Split a path into its subpaths; each closed.
void split(const QPainterPath& path, const QColor& color, std::vector<SvgPart>& parts)
{
    QPainterPath part;
    QPointF start;
    const auto done = [&] {
        if (part.elementCount() < 2)
        {
            part = QPainterPath();
            return;
        }
        SvgPart fresh;
        const QPointF end = part.currentPosition();
        fresh.open = std::abs(end.x() - start.x()) > 1e-9 || std::abs(end.y() - start.y()) > 1e-9;
        part.closeSubpath();
        fresh.length = part.length();
        if (fresh.length > kMinLength)
        {
            fresh.path = part;
            fresh.color = color.name(QColor::HexRgb);
            parts.push_back(std::move(fresh));
        }
        part = QPainterPath();
    };
    for (int i = 0; i < path.elementCount(); ++i)
    {
        const QPainterPath::Element e = path.elementAt(i);
        if (e.type == QPainterPath::MoveToElement)
        {
            done();
            start = QPointF(e.x, e.y);
            part.moveTo(start);
        }
        else if (e.type == QPainterPath::LineToElement)
        {
            part.lineTo(e.x, e.y);
        }
        else if (e.type == QPainterPath::CurveToElement && i + 2 < path.elementCount())
        {
            const QPainterPath::Element two = path.elementAt(i + 1);
            const QPainterPath::Element end = path.elementAt(i + 2);
            part.cubicTo(e.x, e.y, two.x, two.y, end.x, end.y);
            i += 2;
        }
    }
    done();
}

}  // namespace

SvgContours svgContours(const QByteArray& content)
{
    SvgContours result;
    QSvgRenderer reader;
    if (content.isEmpty() || !reader.load(content) || !reader.isValid()) return result;
    result.loaded = true;
    QRectF frame = reader.viewBoxF();
    if (frame.width() <= 0.0 || frame.height() <= 0.0) frame = QRectF(QPointF(0.0, 0.0), QSizeF(reader.defaultSize()));
    if (frame.width() <= 0.0 || frame.height() <= 0.0) frame = QRectF(0.0, 0.0, 100.0, 100.0);
    result.frame = frame;

    // draw in the coordinates of the viewBox: the target is the viewBox itself
    Device device(QSize(std::max(1, static_cast<int>(std::ceil(frame.width()))), std::max(1, static_cast<int>(std::ceil(frame.height())))));
    {
        QPainter painter(&device);
        reader.render(&painter, frame);
    }

    std::vector<SvgPart> all;
    // what is invisible is dropped — QPainter does not even pass on a path without fill and stroke
    for (const Drawn& g : device.writer.all)
        if (g.color.isValid()) split(g.path, g.color, all);

    // beyond kContoursMax: the longest remain, in the order of the file (O2 a)
    if (all.size() > static_cast<std::size_t>(kContoursMax))
    {
        std::vector<std::size_t> slot(all.size());
        std::iota(slot.begin(), slot.end(), std::size_t{0});
        std::stable_sort(slot.begin(), slot.end(), [&all](std::size_t a, std::size_t b) { return all[a].length > all[b].length; });
        slot.resize(static_cast<std::size_t>(kContoursMax));
        std::sort(slot.begin(), slot.end());
        std::vector<SvgPart> keep;
        keep.reserve(slot.size());
        for (const std::size_t p : slot) keep.push_back(std::move(all[p]));
        result.dropped = static_cast<int>(all.size()) - kContoursMax;
        all = std::move(keep);
    }

    // a color that all share is that of the file, not of the contour: then the colors of the series (O3 a)
    if (!all.empty() &&
        std::all_of(all.begin(), all.end(), [&all](const SvgPart& t) { return t.color == all.front().color; }))
        for (SvgPart& t : all) t.color.clear();

    // the check mark: all as long as there are at most kSvgAllSelected, otherwise only the longest (O2 a)
    if (all.size() > static_cast<std::size_t>(kSvgAllSelected))
    {
        const auto longest = std::max_element(all.begin(), all.end(), [](const SvgPart& a, const SvgPart& b) { return a.length < b.length; });
        for (auto it = all.begin(); it != all.end(); ++it) it->selected = it == longest;
    }
    result.parts = std::move(all);
    return result;
}

SvgContours readSvgContours(const QString& file)
{
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) return {};
    return svgContours(source.readAll());
}

}  // namespace lumi::shape
