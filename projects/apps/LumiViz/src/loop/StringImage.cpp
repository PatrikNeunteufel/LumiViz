/**
 * @file StringImage.cpp
 * @brief The string image of the String group (stage 23e)
 */
#include "loop/StringImage.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumi::loop
{

namespace
{

constexpr int kBorder = 14;            ///< left and right: room for nut, bridge and labels
constexpr int kStrokeColor = 0xe8a33d;
constexpr double kPlacementMin = 0.002;   ///< limited the same way as by the pickup point (Instrument.cpp)
constexpr double kPlacementMax = 0.998;

QColor color(int rgb)
{
    return QColor::fromRgb(static_cast<QRgb>(rgb));
}

}  // namespace

StringImage::StringImage(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorStringPicture"));
    setMouseTracking(true);  // the cursor changes as soon as it is over a marker, not only on press
    setToolTip(tr("Nut left, bridge right. Drag pluck to change where the string is plucked;\n"
                  "with Waveguide, drag neck and bridge to move the pickups"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void StringImage::set(double pluckPosition, double scaleLengthMm, const std::array<Pickup, 2>& pickup, bool withPickups)
{
    m_stroke = std::clamp(pluckPosition, kPluckPositionMin, kPluckPositionMax);
    m_scaleLength = scaleLengthMm > 0.0 ? scaleLengthMm : kScaleLengthDefaultMm;
    m_pickups = pickup;
    m_withPickups = withPickups;
    update();
}

int StringImage::left() const
{
    return kBorder;
}

int StringImage::right() const
{
    return std::max(left() + 1, width() - kBorder);
}

int StringImage::stringY() const
{
    return 36;
}

int StringImage::xOf(double shareFromBridge) const
{
    return static_cast<int>(std::lround(right() - shareFromBridge * (right() - left())));
}

double StringImage::shareAt(int x) const
{
    return static_cast<double>(right() - x) / static_cast<double>(right() - left());
}

bool StringImage::draggable(int slot) const
{
    const PickupKind kind = m_pickups[static_cast<std::size_t>(slot)].kind;
    return m_withPickups && kind != PickupKind::None && kind != PickupKind::Piezo;
}

QPoint StringImage::placeOf(Handle handle) const
{
    if (handle == HandleStroke) return {xOf(m_stroke), stringY() - 8};
    if (handle == HandleNeck || handle == HandleBridge)
    {
        const int slot = handle == HandleNeck ? 0 : 1;
        if (!draggable(slot)) return {-1, -1};
        return {xOf(m_pickups[static_cast<std::size_t>(slot)].mmFromBridge / m_scaleLength), stringY() + 14};
    }
    return {-1, -1};
}

StringImage::Handle StringImage::gripAt(QPoint place) const
{
    // above the string the pluck marker, below it the pickups
    if (place.y() <= stringY() + 2)
        return std::abs(place.x() - xOf(m_stroke)) <= kHandleReach ? HandleStroke : NoHandle;
    Handle best = NoHandle;
    int nearest = kHandleReach + 1;
    for (const Handle handle : {HandleNeck, HandleBridge})
    {
        const int slot = handle == HandleNeck ? 0 : 1;
        if (!draggable(slot)) continue;
        const Pickup& a = m_pickups[static_cast<std::size_t>(slot)];
        int distance = std::abs(place.x() - xOf(a.mmFromBridge / m_scaleLength));
        // a humbucker can be grabbed at its second coil too
        if (a.kind == PickupKind::Humbucker)
            distance = std::min(distance, std::abs(place.x() - xOf((a.mmFromBridge + kHumbuckerDistanceMm) / m_scaleLength)));
        if (distance < nearest)
        {
            nearest = distance;
            best = handle;
        }
    }
    return best;
}

void StringImage::showCursor(Handle handle)
{
    if (handle == NoHandle)
        unsetCursor();
    else
        setCursor(Qt::SizeHorCursor);
}

void StringImage::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    m_dragged = gripAt(event->position().toPoint());
    if (m_dragged != NoHandle) mouseMoveEvent(event);
}

void StringImage::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (m_dragged == NoHandle)
    {
        showCursor(gripAt(place));
        return;
    }
    const double share = shareAt(place.x());
    if (m_dragged == HandleStroke)
    {
        const double fresh = std::clamp(share, kPluckPositionMin, kPluckPositionMax);
        m_stroke = fresh;
        update();
        Q_EMIT strokeDragged(fresh);
        return;
    }
    const int slot = m_dragged == HandleNeck ? 0 : 1;
    const double mm = std::round(std::clamp(share, kPlacementMin, kPlacementMax) * m_scaleLength);
    m_pickups[static_cast<std::size_t>(slot)].mmFromBridge = mm;
    update();
    Q_EMIT pickupDragged(slot, mm);
}

void StringImage::mouseReleaseEvent(QMouseEvent* event)
{
    m_dragged = NoHandle;
    showCursor(gripAt(event->position().toPoint()));
}

void StringImage::leaveEvent(QEvent* event)
{
    if (m_dragged == NoHandle) unsetCursor();
    QWidget::leaveEvent(event);
}

void StringImage::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::WindowText);
    QColor dimmed = text;
    dimmed.setAlphaF(0.55);
    const QColor pickupColor = palette().color(QPalette::Highlight);
    const int y = stringY();
    QFont tiny = font();
    tiny.setPointSizeF(tiny.pointSizeF() * 0.85);
    painter.setFont(tiny);
    const QFontMetrics mass(tiny);
    // a label centered below or above x, but inside the image
    const auto drawLabel = [&](int x, int baseline, const QString& word, const QColor& f) {
        const int totalWidth = mass.horizontalAdvance(word);
        const int left = std::clamp(x - totalWidth / 2, 0, std::max(0, width() - totalWidth));
        painter.setPen(f);
        painter.drawText(left, baseline, word);
    };

    // nut and bridge
    painter.setPen(QPen(text, 4, Qt::SolidLine, Qt::FlatCap));
    painter.drawLine(left(), y - 9, left(), y + 9);
    painter.drawLine(right(), y - 9, right(), y + 9);
    // the string
    painter.setPen(QPen(dimmed, 1.6));
    painter.drawLine(left(), y, right(), y);

    // the pickups: below the string, one line per coil
    if (m_withPickups)
        for (int slot = 0; slot < 2; ++slot)
        {
            const Pickup& a = m_pickups[static_cast<std::size_t>(slot)];
            if (a.kind == PickupKind::None) continue;
            const QString name = slot == 0 ? tr("neck") : tr("bridge");
            if (a.kind == PickupKind::Piezo)
            {
                // fixed at the bridge, not draggable
                painter.fillRect(QRect(right() - 6, y + 4, 6, 10), dimmed);
                drawLabel(right() - 3, y + 30, tr("piezo"), dimmed);
                continue;
            }
            std::vector<double> coils = {a.mmFromBridge};
            if (a.kind == PickupKind::Humbucker) coils.push_back(a.mmFromBridge + kHumbuckerDistanceMm);
            for (const double mm : coils)
                painter.fillRect(QRect(xOf(mm / m_scaleLength) - 2, y + 4, 5, 18), pickupColor);
            drawLabel(xOf(a.mmFromBridge / m_scaleLength), y + 36,
                       QStringLiteral("%1 %2 mm").arg(name).arg(static_cast<int>(std::lround(a.mmFromBridge))), pickupColor);
        }

    // the pluck marker: a triangle above the string, its tip on the string
    {
        const int x = xOf(m_stroke);
        QPainterPath triangle;
        triangle.moveTo(x, y - 2);
        triangle.lineTo(x - 7, y - 16);
        triangle.lineTo(x + 7, y - 16);
        triangle.closeSubpath();
        painter.fillPath(triangle, color(kStrokeColor));
        drawLabel(x, y - 20, QStringLiteral("pluck %1 %").arg(static_cast<int>(std::lround(m_stroke * 100.0))),
                   color(kStrokeColor));
    }

    // bottom: what is where, and that something can be dragged
    const int bottom = height() - 4;
    painter.setPen(dimmed);
    painter.drawText(left() - 4, bottom, tr("nut"));
    const QString bridge = tr("bridge");
    painter.drawText(right() + 4 - mass.horizontalAdvance(bridge), bottom, bridge);
    const QString hint = tr("drag the marks · scale %1 mm").arg(static_cast<int>(std::lround(m_scaleLength)));
    painter.drawText((width() - mass.horizontalAdvance(hint)) / 2, bottom, hint);
}

}  // namespace lumi::loop
