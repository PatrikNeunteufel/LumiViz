/**
 * @file Achse.cpp
 * @brief Die gemeinsame Basis der Achsen mit Lineal, Zeilen und Abspielmarke (S109)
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
// Achse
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

int Axis::scrollForMarker(FollowPlayhead art, int inContent, int width, int currentScroll)
{
    // die Marke in der Mitte — am Anfang und am Ende laeuft sie selbst (der Aufrufer klemmt)
    if (art == FollowPlayhead::Continuous) return inContent - width / 2;
    // seitenweise: erst wenn die Marke den Ausschnitt verlaesst, dann steht sie links
    const int inWindow = inContent - currentScroll;
    if (art == FollowPlayhead::PageWise && (inWindow < 0 || inWindow >= width)) return inContent;
    return currentScroll;
}

void Axis::beginNew()
{
    m_position = 0;
    m_rollY = 0;  // ein anderer Inhalt beginnt oben —
    m_rollX = 0;  // und mit der ganzen Laenge auf der Breite (Entscheid Patrik ZO9: a)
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
    // hineingezoomt (S102): der feste Massstab, um `rollX` nach links versetzt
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
    // der Festpunkt: die Zeit unter `xFest` — ueber der Spalte der Namen die
    // an deren rechter Kante
    const int x = std::max(fixedX, headerWidth());
    const double time = static_cast<double>(x - headerWidth() + m_rollX) * old;
    const double fresh = std::max(m_finestPerPixel, old / factor);
    if (fresh >= whole * 0.999)
    {
        // weiter heraus als die ganze Laenge geht es nicht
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
    fit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));  // nur als Anzeige — das Kuerzel fuehrt das Panel
    fit->setShortcutVisibleInContextMenu(true);
    fit->setEnabled(zoomChanged());
    zoom->addSeparator();
    // die Gesten zum Nachlesen (Entscheid Patrik ZO8: a) — grau, nichts zum Anklicken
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
    // das Lineal und zwei Zeilen: was nicht hineinpasst, rollt (S102)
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
    return high >= fontMetrics().ascent();  // die Unterlaengen duerfen ueberstehen
}

void Axis::setRowPercent(int percent, int fixedY)
{
    percent = std::clamp(percent, kHeightMin, kHeightMax);
    if (percent == m_rowPercent) return;
    // der Festpunkt: welche Zeile unter `yFest` liegt, und wie weit in ihr
    const int y = std::max(fixedY, kRulerHeight);
    const int row = rowAt(y);
    const double share = static_cast<double>(y - rowTop(row)) / rowHeight(row);
    m_rowPercent = percent;
    m_rollY = 0;  // `zeileOben` zaehlt jetzt vom Anfang des Inhalts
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
    // passt die ganze Laenge beim festen Massstab wieder auf die Breite (das
    // Fenster ist breiter, der Inhalt kuerzer geworden), ist sie „ganz"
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
    // Alt allein losgelassen schaltet unter Windows die Menueleiste auf
    // die Tastatur. Qt laesst das, sobald sich zwischen Druck und
    // Loslassen die Maus bewegt hat — das Rad zaehlt dabei nicht. Eine
    // Mausbewegung an ein Objekt ohne Wirkung holt es nach.
    QObject nobody;
    QMouseEvent motion(QEvent::MouseMove, event.position(), event.globalPosition(), Qt::NoButton, event.buttons(),
                         event.modifiers());
    QCoreApplication::sendEvent(&nobody, &motion);
}

void Axis::wheelEvent(QWheelEvent* event)
{
    // Entscheid Patrik ZO1: a (S102) — ohne Taste senkrecht rollen, Shift+Rad
    // waagrecht, Ctrl+Rad die Zeit zoomen, Alt+Rad die Zeilenhoehe,
    // Ctrl+Alt+Rad beides.
    const QPoint degree = event->angleDelta();
    const Qt::KeyboardModifiers keys =
        event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    // mit einer Taste kann das System das Rad als waagrecht melden: es zaehlt die Achse, die sich bewegt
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
            // die Hoehe geht in ganzen Schritten: ein feines Rad sammelt, bis es eine Raste ist
            m_radRest += rad;
            const int notches = m_radRest / 120;
            m_radRest -= notches * 120;
            if (notches != 0)
                setRowPercent(m_rowPercent + notches * kHeightStep,
                                 static_cast<int>(event->position().y()));
            detachAltFromMenu(*event);
        }
        event->accept();  // auch am Anschlag: das Rad soll dann nichts anderes rollen
        return;
    }
    // 60 Pixel je Raste — etwa so weit wie die rollende Flaeche, in der die Achse bis S101 lag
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
    // der Inhalt folgt der Maus: nach rechts gezogen rollt er zurueck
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
    // die Striche nur im sichtbaren Stueck Zeit: hineingezoomt waeren es sonst Tausende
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
        // am rechten Rand steht die Beschriftung links vom Strich, sonst waere sie abgeschnitten
        if (x + 6 + p.fontMetrics().horizontalAdvance(marker) > width())
            p.drawText(QRect(x - 83, 0, 80, kRulerHeight - 4), Qt::AlignRight | Qt::AlignVCenter, marker);
        else
            p.drawText(QRect(x + 3, 0, 80, kRulerHeight - 4), Qt::AlignLeft | Qt::AlignVCenter, marker);
    }
    p.setFont(font());
}

// =============================================================================
// AchsenRahmen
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
    // ein gezogener Balken haelt das Mitlaufen an — sonst zoege die Abspielmarke ihn zurueck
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
        // eine Seite: was unter dem Lineal zu sehen ist
        m_vertical->setPageStep(std::max(1, m_axis->height() - Axis::kRulerHeight));
        m_vertical->setValue(m_axis->rollY());
    }
    m_vertical->setVisible(max > 0);  // nur, wenn nicht alle Zeilen ins Fenster passen

    const int maxX = m_axis->rollXMax();
    {
        const QSignalBlocker rest(m_horizontal);
        m_horizontal->setRange(0, maxX);
        // eine Seite: die Zeit, die rechts der Namensspalte zu sehen ist
        m_horizontal->setPageStep(std::max(1, m_axis->width() - m_axis->headerWidth()));
        m_horizontal->setValue(m_axis->rollX());
    }
    m_horizontal->setVisible(maxX > 0);  // nur, wenn in die Zeit hineingezoomt ist
}

}  // namespace lumi::ui
