/**
 * @file BendCurve.cpp
 * @brief Loop: the curve of a bend for editing (stage 26d, S137)
 */

#include "loop/BendCurve.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

BendCurve::BendCurve(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("bendCurve"));
    setMouseTracking(true);
    setToolTip(tr("Drag a point · double-click an empty spot to add one, a point to remove it.\n"
                  "Left to right: the length of the note; up: the bend, in whole tones as in tabs"));
}

void BendCurve::setPoints(const std::vector<BendPoint>& points)
{
    m_points = points;
    // without a bend: a flat line to drag — two points, without bending
    if (m_points.empty()) m_points = {{0.0, 0.0}, {1.0, 0.0}};
    update();
}

QRectF BendCurve::field() const
{
    return QRectF(kBorder + 10, kBorder / 2.0, width() - kBorder - 10 - kBorder / 2.0, height() - kBorder);
}

QPointF BendCurve::placeOf(const BendPoint& point) const
{
    const QRectF f = field();
    return {f.left() + point.time * f.width(), f.bottom() - point.semitones / kBendSemitonesMax * f.height()};
}

BendPoint BendCurve::pointAt(QPointF place) const
{
    const QRectF f = field();
    const double time = std::clamp((place.x() - f.left()) / std::max(1.0, f.width()), 0.0, 1.0);
    const double high = std::clamp((f.bottom() - place.y()) / std::max(1.0, f.height()), 0.0, 1.0) * kBendSemitonesMax;
    return {time, std::round(high / kBendGrid) * kBendGrid};
}

int BendCurve::pointNear(QPointF place) const
{
    int best = -1;
    double distance = 7.0;
    for (std::size_t i = 0; i < m_points.size(); ++i)
    {
        const QPointF d = placeOf(m_points[i]) - place;
        const double distanceHere = std::hypot(d.x(), d.y());
        if (distanceHere <= distance)
        {
            distance = distanceHere;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void BendCurve::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor on = pal.color(QPalette::Highlight);
    p.fillRect(rect(), pal.color(QPalette::Base));
    const QRectF f = field();
    // a fine line per quarter tone, a stronger one per semitone with the height in whole tones
    for (int quarter = 0; quarter <= static_cast<int>(kBendSemitonesMax / kBendGrid); ++quarter)
    {
        const double h = quarter * kBendGrid;
        const double y = placeOf({0.0, h}).y();
        const bool semitone = quarter % 4 == 0;
        QColor line = text;
        line.setAlpha(semitone ? 90 : 30);
        p.setPen(QPen(line, 1.0));
        p.drawLine(QPointF(f.left(), y), QPointF(f.right(), y));
        if (semitone)
        {
            p.setPen(text);
            p.drawText(QRectF(0, y - 9, kBorder + 6, 18), Qt::AlignRight | Qt::AlignVCenter, h == 0.0 ? QStringLiteral("0") : bendText(h));
        }
    }
    for (int part = 0; part <= 4; ++part)
    {
        QColor line = text;
        line.setAlpha(part == 0 || part == 4 ? 90 : 30);
        p.setPen(QPen(line, 1.0));
        const double x = f.left() + f.width() * part / 4.0;
        p.drawLine(QPointF(x, f.top()), QPointF(x, f.bottom()));
    }
    // the curve: before the first point and after the last one it continues horizontally
    QPainterPath curve;
    curve.moveTo(placeOf({0.0, m_points.front().semitones}));
    for (const BendPoint& point : m_points) curve.lineTo(placeOf(point));
    curve.lineTo(placeOf({1.0, m_points.back().semitones}));
    p.setPen(QPen(on, 2.0));
    p.drawPath(curve);
    for (std::size_t i = 0; i < m_points.size(); ++i)
    {
        p.setPen(QPen(text, 1.2));
        p.setBrush(static_cast<int>(i) == m_dragged ? on : pal.color(QPalette::Base));
        p.drawEllipse(placeOf(m_points[i]), 4.5, 4.5);
    }
}

void BendCurve::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    m_dragged = pointNear(event->position());
    update();
}

void BendCurve::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragged < 0 || (event->buttons() & Qt::LeftButton) == 0)
    {
        setCursor(pointNear(event->position()) >= 0 ? Qt::SizeAllCursor : Qt::CrossCursor);
        return;
    }
    BendPoint fresh = pointAt(event->position());
    // between the neighbors: the order of the points stays as it is
    const auto i = static_cast<std::size_t>(m_dragged);
    if (i > 0) fresh.time = std::max(fresh.time, m_points[i - 1].time);
    if (i + 1 < m_points.size()) fresh.time = std::min(fresh.time, m_points[i + 1].time);
    if (fresh == m_points[i]) return;
    m_points[i] = fresh;
    update();
    Q_EMIT changed();
}

void BendCurve::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    m_dragged = -1;
    update();
}

void BendCurve::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    if (const int nearest = pointNear(event->position()); nearest >= 0)
    {
        // remove one — one always stays
        if (m_points.size() > 1) m_points.erase(m_points.begin() + nearest);
    }
    else
    {
        if (m_points.size() >= static_cast<std::size_t>(kBendPointsMax)) return;
        const BendPoint fresh = pointAt(event->position());
        const auto position = std::upper_bound(m_points.begin(), m_points.end(), fresh,
                                             [](const BendPoint& a, const BendPoint& b) { return a.time < b.time; });
        m_points.insert(position, fresh);
    }
    m_dragged = -1;
    update();
    Q_EMIT changed();
}

}  // namespace lumi::loop
