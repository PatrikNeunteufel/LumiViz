/**
 * @file SignalWeg.cpp
 * @brief Loop: die Zeile „Signal path"
 */

#include "loop/SignalPath.hpp"

#include <QApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

namespace lumi::loop
{

namespace
{

constexpr int kBoxWidth = 64;  ///< mindestens; sonst so breit wie sein Text
constexpr int kBoxHeight = 38;
constexpr int kBoxPadding = 7;    ///< Luft links und rechts vom Text
constexpr int kAddWidth = 56;
constexpr int kArrow = 14;         ///< der Platz zwischen zwei Kaesten: dort steht der Pfeil
constexpr int kRowSpacing = 6;
constexpr int kBorder = 1;           ///< Luft fuer den kraeftigen Rand des gewaehlten Kastens

}  // namespace

SignalPath::SignalPath(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);  // der Zeiger sagt, was sich greifen laesst
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void SignalPath::setBoxes(std::vector<PathBox> boxes, int selected, bool addPossible, const QString& addText)
{
    m_boxes = std::move(boxes);
    m_selected = selected >= 0 && selected < static_cast<int>(m_boxes.size()) ? selected : -1;
    m_addPossible = addPossible;
    m_addText = addText;
    arrangeBoxes();
    update();
}

void SignalPath::setBoxValue(int slot, const QString& value)
{
    if (slot < 0 || slot >= static_cast<int>(m_boxes.size())) return;
    if (m_boxes[static_cast<std::size_t>(slot)].value == value) return;
    m_boxes[static_cast<std::size_t>(slot)].value = value;
    arrangeBoxes();
    update();
}

void SignalPath::arrangeBoxes()
{
    m_rects.assign(m_boxes.size(), QRect());
    m_add = QRect();
    const int totalWidth = std::max(width(), kBoxWidth + 2 * kBorder);
    int x = kBorder;
    int row = 0;
    const auto set = [&](int b) {
        if (x > kBorder && x + b > totalWidth - kBorder)
        {
            x = kBorder;
            ++row;
        }
        const QRect r(x, kBorder + row * (kBoxHeight + kRowSpacing), b, kBoxHeight);
        x += b + kArrow;
        return r;
    };
    // jeder Kasten ist so breit wie sein Text: ein abgeschnittener Kurzwert sagt nichts
    // (im Bild aus dem Test gesehen: „High-pass …“)
    const QFontMetrics bold(titleFont());
    const QFontMetrics tiny(valueFont());
    for (std::size_t i = 0; i < m_boxes.size(); ++i)
    {
        // der Knopf Add steht vor dem letzten Kasten
        if (i + 1 == m_boxes.size() && m_boxes.size() >= 2)
            m_add = set(std::max(kAddWidth, tiny.horizontalAdvance(m_addText) + 2 * kBoxPadding));
        const int text = std::max(bold.horizontalAdvance(m_boxes[i].title), tiny.horizontalAdvance(m_boxes[i].value));
        m_rects[i] = set(std::max(kBoxWidth, text + 2 * kBoxPadding + 2));
    }
    const int rows = row + 1;
    if (rows != m_rows)
    {
        m_rows = rows;
        updateGeometry();
    }
}

QFont SignalPath::titleFont() const
{
    QFont bold = font();
    bold.setBold(true);
    return bold;
}

QFont SignalPath::valueFont() const
{
    QFont tiny = font();
    if (tiny.pointSizeF() > 0.0) tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    return tiny;
}

QSize SignalPath::sizeHint() const
{
    return {4 * (kBoxWidth + kArrow), 2 * kBorder + m_rows * kBoxHeight + (m_rows - 1) * kRowSpacing};
}

QSize SignalPath::minimumSizeHint() const
{
    return {kBoxWidth + 2 * kBorder, sizeHint().height()};
}

QRect SignalPath::boxRect(int slot) const
{
    return slot >= 0 && slot < static_cast<int>(m_rects.size()) ? m_rects[static_cast<std::size_t>(slot)] : QRect();
}

QRect SignalPath::addRect() const
{
    return m_add;
}

int SignalPath::boxAt(QPoint place) const
{
    for (std::size_t i = 0; i < m_rects.size(); ++i)
        if (m_rects[i].contains(place)) return static_cast<int>(i);
    return -1;
}

bool SignalPath::draggable(int slot) const
{
    return slot > 0 && slot + 1 < static_cast<int>(m_boxes.size());
}

int SignalPath::targetAt(QPoint place) const
{
    // der Baustein, dessen Mitte dem Punkt am naechsten liegt
    int best = -1;
    int distance = std::numeric_limits<int>::max();
    for (int i = 1; i + 1 < static_cast<int>(m_rects.size()); ++i)
    {
        const QPoint center = m_rects[static_cast<std::size_t>(i)].center();
        // die Zeile zaehlt mehr als die Spalte: wer in der zweiten Zeile zieht, meint sie
        const int d = std::abs(center.x() - place.x()) + 4 * std::abs(center.y() - place.y());
        if (d < distance)
        {
            distance = d;
            best = i;
        }
    }
    return best;
}

void SignalPath::showCursor(QPoint place)
{
    if (m_isDragging)
    {
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    const int slot = boxAt(place);
    if (draggable(slot) && static_cast<int>(m_boxes.size()) > 3)
        setCursor(Qt::OpenHandCursor);  // er laesst sich ziehen
    else if (slot >= 0 || (m_add.contains(place) && m_addPossible))
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
}

void SignalPath::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrangeBoxes();
}

void SignalPath::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    if (m_add.contains(place))
    {
        if (m_addPossible) Q_EMIT addRequested(m_add.bottomLeft());
        return;
    }
    const int slot = boxAt(place);
    if (slot < 0) return;
    m_pressed = slot;
    m_pressPlace = place;
    if (slot != m_selected)
    {
        m_selected = slot;
        update();
        Q_EMIT selectedChanged(slot);
    }
}

void SignalPath::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (m_pressed >= 0 && draggable(m_pressed) && !m_isDragging &&
        (place - m_pressPlace).manhattanLength() >= QApplication::startDragDistance())
        m_isDragging = true;
    if (m_isDragging)
    {
        const int target = targetAt(place);
        if (target != m_target)
        {
            m_target = target;
            update();
        }
    }
    showCursor(place);
}

void SignalPath::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    const int from = m_pressed;
    const int to = m_isDragging ? m_target : -1;
    m_pressed = -1;
    m_isDragging = false;
    m_target = -1;
    update();
    showCursor(event->position().toPoint());
    if (from >= 0 && to >= 0 && to != from) Q_EMIT shifted(from, to);
}

void SignalPath::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    if (!m_isDragging) unsetCursor();
}

bool SignalPath::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip)
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        const int slot = boxAt(help->pos());
        QString text;
        if (m_add.contains(help->pos()))
            text = m_addPossible ? tr("Add a block behind the selected one") : tr("The path is full");
        else if (slot >= 0)
        {
            text = m_boxes[static_cast<std::size_t>(slot)].help;
            if (text.isEmpty())
                text = draggable(slot) ? tr("Click to show its controls — drag to move it along the path")
                                      : tr("Click to show its controls");
        }
        if (text.isEmpty())
            QToolTip::hideText();
        else
            QToolTip::showText(help->globalPos(), text, this);
        return true;
    }
    return QWidget::event(event);
}

QColor SignalPath::deviationColor(const QPalette& colors)
{
    // auf dunklem Grund ein helles Bernstein, auf hellem ein dunkles — beide heben sich vom Blau der Wahl ab
    return colors.color(QPalette::Window).lightness() < 128 ? QColor(0xF0, 0xA0, 0x30) : QColor(0xA8, 0x62, 0x00);
}

QColor SignalPath::deviationArea(const QPalette& colors)
{
    // der Grund eines Kastens, zu einem guten Fuenftel in Bernstein getoent
    constexpr double kShare = 0.22;
    const QColor reason = colors.color(QPalette::Base);
    const QColor tone = deviationColor(colors);
    return QColor::fromRgbF(reason.redF() + (tone.redF() - reason.redF()) * kShare,
                            reason.greenF() + (tone.greenF() - reason.greenF()) * kShare,
                            reason.blueF() + (tone.blueF() - reason.blueF()) * kShare);
}

QColor SignalPath::deviationText(const QPalette& colors)
{
    // auf der getoenten Flaeche muss der Kurzwert sauber zu lesen sein (Patrik S119): im dunklen
    // Design heller, im hellen dunkler als der Ton der Flaeche — der Test misst den Abstand
    return colors.color(QPalette::Window).lightness() < 128 ? QColor(0xFF, 0xE0, 0xA8) : QColor(0x5C, 0x33, 0x00);
}

void SignalPath::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPalette colors = palette();
    // der Rand aus der Schriftfarbe: `Mid` war im dunklen Design kaum zu sehen — und mit ihm
    // nicht, dass die Envelope gestrichelt umrandet ist (im Bild aus dem Test gesehen)
    QColor rim = colors.color(QPalette::WindowText);
    rim.setAlpha(120);
    const QColor choice = colors.color(QPalette::Highlight);
    const QColor textFont = colors.color(QPalette::WindowText);
    const QColor matt = colors.color(QPalette::Disabled, QPalette::WindowText);
    const QFont bold = titleFont();
    const QFont tiny = valueFont();

    // --- die Pfeile: von jedem Stueck zum naechsten in derselben Zeile
    std::vector<QRect> sequence;
    for (std::size_t i = 0; i < m_rects.size(); ++i)
    {
        if (i + 1 == m_rects.size() && !m_add.isNull()) sequence.push_back(m_add);
        sequence.push_back(m_rects[i]);
    }
    p.setPen(QPen(matt, 1.2));
    for (std::size_t i = 0; i + 1 < sequence.size(); ++i)
    {
        if (sequence[i].top() != sequence[i + 1].top()) continue;  // Umbruch: kein Pfeil ueber die Zeile
        const int y = sequence[i].center().y();
        const int from = sequence[i].right() + 3;
        const int to = sequence[i + 1].left() - 3;
        p.drawLine(from, y, to, y);
        p.drawLine(to - 4, y - 3, to, y);
        p.drawLine(to - 4, y + 3, to, y);
    }

    // --- die Kaesten
    for (std::size_t i = 0; i < m_boxes.size(); ++i)
    {
        const PathBox& box = m_boxes[i];
        const QRect r = m_rects[i];
        const bool fixed = !draggable(static_cast<int>(i));
        const bool selected = static_cast<int>(i) == m_selected;
        QPen pen(selected ? choice : rim, selected ? 2.0 : box.dashed ? 1.4 : 1.0);
        if (box.dashed) pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        // weicht ab: die Flaeche bernsteinfarben getoent — der Rand bleibt frei fuer die Wahl,
        // die Toenung ist auch am gewaehlten Kasten zu sehen (Vorschlag Patrik S119)
        const QColor area = box.deviates ? deviationArea(colors) : colors.color(QPalette::Base);
        p.setBrush(fixed ? QBrush(Qt::NoBrush) : QBrush(area));  // fest: ohne Flaeche, grau geschrieben
        p.setOpacity(m_isDragging && static_cast<int>(i) == m_pressed ? 0.5 : 1.0);
        p.drawRoundedRect(r, 5, 5);
        const QRect inner = r.adjusted(kBoxPadding, 3, -kBoxPadding, -3);
        p.setPen(fixed || box.matt ? matt : textFont);
        p.setFont(bold);
        p.drawText(QRect(inner.left(), inner.top(), inner.width(), inner.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(box.title, Qt::ElideRight, inner.width()));
        p.setPen(box.deviates ? deviationText(colors) : fixed || box.matt ? matt : textFont);
        p.setFont(tiny);
        p.drawText(QRect(inner.left(), inner.center().y(), inner.width(), inner.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(box.value, Qt::ElideRight, inner.width()));
        p.setOpacity(1.0);
    }

    // --- der Knopf Add
    if (!m_add.isNull())
    {
        p.setPen(QPen(m_addPossible ? rim : matt, 1.0, m_addPossible ? Qt::SolidLine : Qt::DotLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(m_add.adjusted(0, 6, 0, -6), 5, 5);
        p.setPen(m_addPossible ? textFont : matt);
        p.setFont(tiny);
        p.drawText(m_add, Qt::AlignCenter, m_addText);
    }

    // --- beim Ziehen: ein Strich, wo der Baustein hinkaeme
    if (m_isDragging && m_target >= 0 && m_target != m_pressed)
    {
        const QRect target = m_rects[static_cast<std::size_t>(m_target)];
        const int x = m_target < m_pressed ? target.left() - kArrow / 2 : target.right() + kArrow / 2;
        p.setPen(QPen(choice, 3.0));
        p.drawLine(x, target.top(), x, target.bottom());
    }
}

}  // namespace lumi::loop
