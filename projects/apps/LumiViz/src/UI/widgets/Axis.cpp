/**
 * @file Axis.cpp
 * @brief The shared base of the axes with ruler, rows and playhead (S109)
 */

#include "UI/widgets/Axis.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QFont>
#include <QFontMetrics>
#include <QGridLayout>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace lumi::ui
{

// =============================================================================
// Axis
// =============================================================================

Axis::Axis(int headerRows, double finestPerPixel, QWidget* parent)
    : QWidget(parent), m_headerRows(headerRows), m_finestPerPixel(finestPerPixel)
{
}

void Axis::setHeaderShare(int percent)
{
    percent = std::max(10, percent);
    if (percent == m_headerShare) return;
    m_headerShare = percent;
    updateGeometry();
    adjustScrolling();
    update();
}

void Axis::setPosition(std::int64_t position)
{
    if (position == m_position) return;
    m_position = position;
    followMarker();
    update();
}

void Axis::followMarker()
{
    if (m_followPlayhead == FollowPlayhead::Off || showsWholeTime() || m_buttonDown || m_scrollBarHeld) return;
    const int inContent = static_cast<int>(std::floor(static_cast<double>(m_position) / unitsPerPixel() + 0.5));
    const int target = scrollForMarker(m_followPlayhead, inContent, timeWidth(), m_rollX);
    if (target != m_rollX) setRollX(target);
}

int Axis::scrollForMarker(FollowPlayhead kind, int inContent, int width, int currentScroll)
{
    // the marker in the middle — at the start and at the end it moves itself (the caller clamps)
    if (kind == FollowPlayhead::Continuous) return inContent - width / 2;
    // page-wise: only when the marker leaves the visible section, then it is at the left
    const int inWindow = inContent - currentScroll;
    if (kind == FollowPlayhead::PageWise && (inWindow < 0 || inWindow >= width)) return inContent;
    return currentScroll;
}

void Axis::beginNew()
{
    m_position = 0;
    m_rollY = 0;  // different content starts at the top —
    m_rollX = 0;  // and with the whole length across the width (Patrik's decision ZO9: a)
    m_unitsPerPixel = 0.0;
}

int Axis::timeWidth() const
{
    return std::max(1, width() - headerWidth() - kBorder);
}

int Axis::xOf(std::int64_t position) const
{
    if (m_length <= 0) return headerWidth();
    if (showsWholeTime())
        return headerWidth() + static_cast<int>(static_cast<double>(position) / static_cast<double>(m_length) *
                                                  timeWidth() + 0.5);
    // zoomed in (S102): the fixed scale, shifted left by `rollX`
    return headerWidth() + static_cast<int>(std::floor(static_cast<double>(position) / unitsPerPixel() + 0.5)) -
           m_rollX;
}

std::int64_t Axis::positionOf(int x) const
{
    if (m_length <= 0) return 0;
    if (showsWholeTime())
    {
        const double share = static_cast<double>(x - headerWidth()) / static_cast<double>(timeWidth());
        return std::clamp<std::int64_t>(
            static_cast<std::int64_t>(share * static_cast<double>(m_length) + 0.5), 0, m_length);
    }
    const double units = static_cast<double>(x - headerWidth() + m_rollX) * unitsPerPixel();
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor(units + 0.5)), 0, m_length);
}

double Axis::unitsPerPixelWhole() const
{
    return m_length > 0 ? static_cast<double>(m_length) / timeWidth() : 1.0;
}

double Axis::unitsPerPixel() const
{
    const double whole = unitsPerPixelWhole();
    return m_unitsPerPixel > 0.0 ? std::min(m_unitsPerPixel, whole) : whole;
}

int Axis::rollXMax() const
{
    if (showsWholeTime() || m_length <= 0) return 0;
    const int content = static_cast<int>(std::ceil(static_cast<double>(m_length) / unitsPerPixel()));
    return std::max(0, content - timeWidth());
}

void Axis::setRollX(int x)
{
    x = std::clamp(x, 0, rollXMax());
    if (x == m_rollX) return;
    m_rollX = x;
    update();
    Q_EMIT scrollingChanged();
}

void Axis::zoomTime(double factor, int fixedX)
{
    if (!isLoaded() || m_length <= 0 || factor <= 0.0) return;
    const double whole = unitsPerPixelWhole();
    const double old = unitsPerPixel();
    // the fixed point: the time under `fixedX` — over the column of names the
    // one at its right edge
    const int x = std::max(fixedX, headerWidth());
    const double time = static_cast<double>(x - headerWidth() + m_rollX) * old;
    const double fresh = std::max(m_finestPerPixel, old / factor);
    if (fresh >= whole * 0.999)
    {
        // it cannot zoom out further than the whole length
        m_unitsPerPixel = 0.0;
        m_rollX = 0;
    }
    else
    {
        m_unitsPerPixel = fresh;
        m_rollX = std::clamp(static_cast<int>(std::floor(time / fresh + 0.5)) - (x - headerWidth()), 0, rollXMax());
    }
    update();
    Q_EMIT scrollingChanged();
}

void Axis::resetZoom()
{
    showWholeTime();
    setRowPercent(100);
}

QStringList Axis::zoomGestures()
{
    return {tr("Ctrl+Wheel — zoom the time"),
            tr("Alt+Wheel — zoom the row height"),
            tr("Ctrl+Alt+Wheel — zoom both"),
            tr("Wheel — scroll up and down"),
            tr("Shift+Wheel — scroll sideways"),
            tr("Middle mouse button — drag the view")};
}

void Axis::fillZoomMenu(QMenu& menu)
{
    QMenu* zoom = menu.addMenu(tr("Zoom"));
    QAction* fit = zoom->addAction(tr("Fit"), this, [this] { resetZoom(); });
    fit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));  // display only — the shortcut is handled by the panel
    fit->setShortcutVisibleInContextMenu(true);
    fit->setEnabled(zoomChanged());
    zoom->addSeparator();
    // the gestures to look up (Patrik's decision ZO8: a) — gray, nothing to click
    for (const QString& gesture : zoomGestures()) zoom->addAction(gesture)->setEnabled(false);
}

void Axis::showWholeTime()
{
    if (showsWholeTime()) return;
    m_unitsPerPixel = 0.0;
    m_rollX = 0;
    update();
    Q_EMIT scrollingChanged();
}

int Axis::yOfRow(int row) const
{
    return rowTop(row) + rowHeight(row) / 2;
}

QSize Axis::sizeHint() const
{
    return {640, contentHeight()};
}

QSize Axis::minimumSizeHint() const
{
    // the ruler and two rows: what does not fit scrolls (S102)
    return {headerWidth() + 160, kRulerHeight + 2 * kRowHeight};
}

int Axis::contentHeight() const
{
    return kRulerHeight + m_headerRows * headerRowHeight() + rowCount() * channelHeight() + 4;
}

int Axis::rowAt(int y) const
{
    if (y < kRulerHeight) return kNoRow;
    const int inContent = y + m_rollY;
    const int rowsTop = kRulerHeight + m_headerRows * headerRowHeight();
    if (inContent < rowsTop)
        return std::clamp((inContent - kRulerHeight) / headerRowHeight(), 0, m_headerRows - 1) - m_headerRows;
    return (inContent - rowsTop) / channelHeight();
}

bool Axis::nameFits(int high) const
{
    return high >= fontMetrics().ascent();  // the descenders may protrude
}

void Axis::setRowPercent(int percent, int fixedY)
{
    percent = std::clamp(percent, kHeightMin, kHeightMax);
    if (percent == m_rowPercent) return;
    // the fixed point: which row lies under `fixedY`, and how far into it
    const int y = std::max(fixedY, kRulerHeight);
    const int row = rowAt(y);
    const double share = static_cast<double>(y - rowTop(row)) / rowHeight(row);
    m_rowPercent = percent;
    m_rollY = 0;  // `rowTop` now counts from the start of the content
    m_rollY = std::clamp(rowTop(row) + static_cast<int>(share * rowHeight(row) + 0.5) - y, 0,
                         rollYMax());
    updateGeometry();
    update();
    Q_EMIT scrollingChanged();
    Q_EMIT rowPercentChanged(m_rowPercent);
}

int Axis::rollYMax() const
{
    return std::max(0, contentHeight() - height());
}

void Axis::setRollY(int y)
{
    y = std::clamp(y, 0, rollYMax());
    if (y == m_rollY) return;
    m_rollY = y;
    update();
    Q_EMIT scrollingChanged();
}

void Axis::adjustScrolling()
{
    m_rollY = std::clamp(m_rollY, 0, rollYMax());
    // if the whole length fits the width again at the fixed scale (the window
    // has become wider, the content shorter), it is "whole"
    if (m_unitsPerPixel > 0.0 && m_unitsPerPixel >= unitsPerPixelWhole() * 0.999) m_unitsPerPixel = 0.0;
    m_rollX = std::clamp(m_rollX, 0, rollXMax());
    Q_EMIT scrollingChanged();
}

void Axis::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    adjustScrolling();
}

void Axis::detachAltFromMenu(const QWheelEvent& event)
{
    // Releasing Alt on its own switches the menu bar to the keyboard on Windows.
    // Qt refrains from this as soon as the mouse has moved between press and
    // release — the wheel does not count for that. A mouse move sent to an
    // object without effect makes up for it.
    QObject nobody;
    QMouseEvent motion(QEvent::MouseMove, event.position(), event.globalPosition(), Qt::NoButton, event.buttons(),
                         event.modifiers());
    QCoreApplication::sendEvent(&nobody, &motion);
}

void Axis::wheelEvent(QWheelEvent* event)
{
    // Patrik's decision ZO1: a (S102) — without a key scroll vertically, Shift+wheel
    // horizontally, Ctrl+wheel zooms the time, Alt+wheel the row height,
    // Ctrl+Alt+wheel both.
    const QPoint degree = event->angleDelta();
    const Qt::KeyboardModifiers keys =
        event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    // with a key held, the system may report the wheel as horizontal: the axis that moves counts
    const int rad = degree.y() != 0 ? degree.y() : degree.x();

    const bool time = keys == Qt::ControlModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    const bool height = keys == Qt::AltModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    if (time || height)
    {
        if (!isLoaded() || rad == 0)
        {
            event->ignore();
            return;
        }
        if (time) zoomTime(std::pow(kZoomStep, rad / 120.0), static_cast<int>(event->position().x()));
        if (height)
        {
            // the height moves in whole steps: a fine wheel accumulates until it makes one notch
            m_wheelRest += rad;
            const int notches = m_wheelRest / 120;
            m_wheelRest -= notches * 120;
            if (notches != 0)
                setRowPercent(m_rowPercent + notches * kHeightStep,
                                 static_cast<int>(event->position().y()));
            detachAltFromMenu(*event);
        }
        event->accept();  // also at the limit: the wheel must not scroll anything else then
        return;
    }
    // 60 pixels per notch — about as far as the scroll area the axis was in until S101
    const bool transverse = keys == Qt::ShiftModifier ||
                      (keys == Qt::NoModifier && std::abs(degree.x()) > std::abs(degree.y()));
    if (transverse)
    {
        const int path = keys == Qt::ShiftModifier ? rad : degree.x();
        const int previous = m_rollX;
        setRollX(m_rollX - path * 60 / 120);
        event->setAccepted(m_rollX != previous);
        return;
    }
    if (keys != Qt::NoModifier || rollYMax() <= 0 || degree.y() == 0)
    {
        event->ignore();
        return;
    }
    const int previous = m_rollY;
    setRollY(m_rollY - degree.y() * 60 / 120);
    event->setAccepted(m_rollY != previous);
}

void Axis::beginPanning(QPoint place)
{
    m_isPanning = true;
    m_panStart = place;
    m_panScroll = QPoint(m_rollX, m_rollY);
    setCursor(Qt::ClosedHandCursor);
}

void Axis::panTo(QPoint place)
{
    // the content follows the mouse: dragged to the right it scrolls back
    setRollX(m_panScroll.x() - (place.x() - m_panStart.x()));
    setRollY(m_panScroll.y() - (place.y() - m_panStart.y()));
}

void Axis::finishPanning()
{
    m_isPanning = false;
    unsetCursor();
}

Axis::Areas Axis::areas() const
{
    Areas f;
    f.ruler = QRect(0, 0, width(), kRulerHeight);
    f.rows = QRect(0, kRulerHeight, width(), std::max(0, height() - kRulerHeight));
    f.rulerTime = f.ruler.adjusted(headerWidth() - 1, 0, 0, 0);
    f.rowsTime = f.rows.adjusted(headerWidth() - 1, 0, 0, 0);
    return f;
}

void Axis::drawRulerTicks(QPainter& p, std::int64_t step, int bottom,
                                 const std::function<QString(std::int64_t)>& label) const
{
    const QColor text = palette().color(QPalette::Text);
    QColor line = text;
    line.setAlpha(50);
    // the ticks only in the visible stretch of time: zoomed in there would otherwise be thousands
    const std::int64_t from = positionOf(headerWidth()) / step * step;
    const std::int64_t to = std::min(m_length, positionOf(width()) + step);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    for (std::int64_t position = from; position <= to; position += step)
    {
        const int x = xOf(position);
        p.setPen(line);
        p.drawLine(x, kRulerHeight - 6, x, bottom);
        p.setPen(text);
        const QString marker = label(position);
        // at the right edge the label is to the left of the tick, otherwise it would be cut off
        if (x + 6 + p.fontMetrics().horizontalAdvance(marker) > width())
            p.drawText(QRect(x - 83, 0, 80, kRulerHeight - 4), Qt::AlignRight | Qt::AlignVCenter, marker);
        else
            p.drawText(QRect(x + 3, 0, 80, kRulerHeight - 4), Qt::AlignLeft | Qt::AlignVCenter, marker);
    }
    p.setFont(font());
}

// =============================================================================
// AxisFrame
// =============================================================================

AxisFrame::AxisFrame(Axis* axis, QWidget* parent) : QWidget(parent), m_axis(axis)
{
    m_vertical = new QScrollBar(Qt::Vertical, this);
    m_vertical->setSingleStep(20);
    m_horizontal = new QScrollBar(Qt::Horizontal, this);
    m_horizontal->setSingleStep(20);
    auto* gridValue = new QGridLayout(this);
    gridValue->setContentsMargins(0, 0, 0, 0);
    gridValue->setSpacing(0);
    gridValue->addWidget(axis, 0, 0);
    gridValue->addWidget(m_vertical, 0, 1);
    gridValue->addWidget(m_horizontal, 1, 0);
    gridValue->setRowStretch(0, 1);
    gridValue->setColumnStretch(0, 1);
    connect(axis, &Axis::scrollingChanged, this, &AxisFrame::syncScrollBars);
    connect(m_vertical, &QScrollBar::valueChanged, axis, &Axis::setRollY);
    connect(m_horizontal, &QScrollBar::valueChanged, axis, &Axis::setRollX);
    // a dragged bar pauses the following — otherwise the playhead would pull it back
    for (QScrollBar* beam : {m_vertical, m_horizontal})
    {
        connect(beam, &QScrollBar::sliderPressed, axis, [axis] { axis->holdFollowPlayhead(true); });
        connect(beam, &QScrollBar::sliderReleased, axis, [axis] { axis->holdFollowPlayhead(false); });
    }
    syncScrollBars();
}

void AxisFrame::syncScrollBars()
{
    const int max = m_axis->rollYMax();
    {
        const QSignalBlocker rest(m_vertical);
        m_vertical->setRange(0, max);
        // one page: what is visible below the ruler
        m_vertical->setPageStep(std::max(1, m_axis->height() - Axis::kRulerHeight));
        m_vertical->setValue(m_axis->rollY());
    }
    m_vertical->setVisible(max > 0);  // only if not all rows fit into the window

    const int maxX = m_axis->rollXMax();
    {
        const QSignalBlocker rest(m_horizontal);
        m_horizontal->setRange(0, maxX);
        // one page: the time visible to the right of the name column
        m_horizontal->setPageStep(std::max(1, m_axis->width() - m_axis->headerWidth()));
        m_horizontal->setValue(m_axis->rollX());
    }
    m_horizontal->setVisible(maxX > 0);  // only if the time is zoomed in
}

}  // namespace lumi::ui
