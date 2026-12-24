/**
 * @file CoreCurveEditor.cpp
 * @brief Loop: edit a curve over the keyboard (§6a item 5, UF12 a; stage 31g)
 */

#include "loop/CoreCurveEditor.hpp"

#include "UI/widgets/OperationHelp.hpp"
#include "loop/Instrument.hpp"  // toneName

#include <QAction>
#include <QContextMenuEvent>
#include <QMenu>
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

constexpr double kLeft = 54.0;
constexpr double kRight = 10.0;
constexpr double kTop = 8.0;
constexpr double kBottom = 20.0;

QString shortNumber(double value)
{
    const double magnitude = std::abs(value);
    if (magnitude >= 1000.0 && magnitude < 1e5) return QString::number(value, 'f', 0);
    return QString::number(value, 'g', 3);
}

/// To three significant digits, as it is displayed.
double rounded3(double value)
{
    return QString::number(value, 'g', 3).toDouble();
}

std::vector<core_models::NoteValue>::iterator search(std::vector<core_models::NoteValue>& list, int note)
{
    return std::find_if(list.begin(), list.end(), [note](const core_models::NoteValue& p) { return p.note == note; });
}

void setSorted(std::vector<core_models::NoteValue>& list, int note, double value)
{
    if (const auto place = search(list, note); place != list.end())
    {
        place->value = value;
        return;
    }
    list.insert(std::upper_bound(list.begin(), list.end(), note, [](int n, const core_models::NoteValue& p) { return n < p.note; }),
                 core_models::NoteValue{note, value});
}

}  // namespace

CoreCurveEditor::CoreCurveEditor(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorCoreCurveEditor"));
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void CoreCurveEditor::set(const core_models::Curve& curve, const Spec& spec)
{
    if (m_drag.note >= 0) return;  // a drag is in progress: the drag applies
    m_curve = curve;
    m_spec = spec;
    measureRange();
    setToolTip(spec.editable ? tr("Drag a point (Shift: value only) · double-click: new point · right-click a key: a value of its own")
                                  : tr("Tuned by the program from the other values — not edited by hand"));
    update();
}

void CoreCurveEditor::setComparison(const core_models::Curve& curve, core_models::Scale scale, const QString& title)
{
    m_comparison = curve;
    m_comparisonScale = scale;
    m_comparisonTitle = title;
    update();
}

QRectF CoreCurveEditor::field() const
{
    return QRectF(rect()).adjusted(kLeft, kTop, -kRight, -kBottom);
}

void CoreCurveEditor::measureRange()
{
    const Spec& a = m_spec;
    double tiny = core_models::valueAtNote(m_curve, a.noteMin, a.scale), large = tiny;
    for (int note = a.noteMin; note <= a.noteMax; ++note)
    {
        const double w = core_models::valueAtNote(m_curve, note, a.scale);
        tiny = std::min(tiny, w);
        large = std::max(large, w);
    }
    if (a.scale == core_models::Scale::Logarithmic && tiny > 0.0)
    {
        const double air = std::max(std::pow(large / tiny, 0.3), 1.5);
        m_bottom = tiny / air;
        m_top = large * air;
    }
    else
    {
        double air = 0.3 * (large - tiny);
        if (air <= 0.0) air = tiny != 0.0 ? 0.5 * std::abs(tiny) : 0.1 * (a.to - a.from);
        m_bottom = tiny - air;
        m_top = large + air;
    }
    m_bottom = std::max(m_bottom, a.from);
    m_top = std::min(m_top, a.to);
    if (!(m_top > m_bottom))
    {
        m_bottom = a.from;
        m_top = a.to > a.from ? a.to : a.from + 1.0;
    }
}

QPointF CoreCurveEditor::placeOf(int note, double value) const
{
    const QRectF f = field();
    const int span = std::max(1, m_spec.noteMax - m_spec.noteMin);
    const bool log = m_spec.scale == core_models::Scale::Logarithmic && m_bottom > 0.0 && value > 0.0;
    const double u = log ? std::log(value / m_bottom) / std::log(m_top / m_bottom) : (value - m_bottom) / (m_top - m_bottom);
    return {f.left() + f.width() * (note - m_spec.noteMin) / span, f.bottom() - u * f.height()};
}

int CoreCurveEditor::noteAt(double x) const
{
    const QRectF f = field();
    const int span = std::max(1, m_spec.noteMax - m_spec.noteMin);
    const double u = f.width() > 0.0 ? (x - f.left()) / f.width() : 0.0;
    return std::clamp(m_spec.noteMin + static_cast<int>(std::lround(u * span)), m_spec.noteMin, m_spec.noteMax);
}

double CoreCurveEditor::valueAtPlace(double y) const
{
    const QRectF f = field();
    const double u = f.height() > 0.0 ? std::clamp((f.bottom() - y) / f.height(), 0.0, 1.0) : 0.0;
    const bool log = m_spec.scale == core_models::Scale::Logarithmic && m_bottom > 0.0;
    const double w = log ? m_bottom * std::pow(m_top / m_bottom, u) : m_bottom + u * (m_top - m_bottom);
    return std::clamp(rounded3(w), m_spec.from, m_spec.to);
}

CoreCurveEditor::Handle CoreCurveEditor::handleAt(QPointF where) const
{
    Handle best;
    double nearest = kHandleReach;
    const auto check = [&](const std::vector<core_models::NoteValue>& list, bool own) {
        for (const core_models::NoteValue& p : list)
        {
            if (p.note < m_spec.noteMin || p.note > m_spec.noteMax) continue;
            const QPointF d = placeOf(p.note, p.value) - where;
            const double farEnd = std::hypot(d.x(), d.y());
            if (farEnd > nearest || (farEnd == nearest && best.note >= 0)) continue;
            nearest = farEnd;
            best = Handle{own, p.note};
        }
    };
    check(m_curve.deviations, true);
    check(m_curve.points, false);
    return best;
}

void CoreCurveEditor::notify()
{
    measureRange();
    update();
    Q_EMIT curveChanged(core_models::Curve(m_curve));  // a copy: the receiver sets the curve anew
}

bool CoreCurveEditor::insertPoint(int note, double value)
{
    if (!m_spec.editable) return false;
    setSorted(m_curve.points, std::clamp(note, m_spec.noteMin, m_spec.noteMax), std::clamp(value, m_spec.from, m_spec.to));
    notify();
    return true;
}

bool CoreCurveEditor::removePoint(int note)
{
    const auto place = search(m_curve.points, note);
    if (!m_spec.editable || place == m_curve.points.end() || m_curve.points.size() < 2) return false;
    m_curve.points.erase(place);
    notify();
    return true;
}

bool CoreCurveEditor::setOwn(int note, double value)
{
    if (!m_spec.editable || note < m_spec.noteMin || note > m_spec.noteMax) return false;
    setSorted(m_curve.deviations, note, std::clamp(value, m_spec.from, m_spec.to));
    notify();
    return true;
}

bool CoreCurveEditor::removeOwn(int note)
{
    const auto place = search(m_curve.deviations, note);
    if (!m_spec.editable || place == m_curve.deviations.end()) return false;
    m_curve.deviations.erase(place);
    notify();
    return true;
}

void CoreCurveEditor::askValue(int note, bool own)
{
    const auto& list = own ? m_curve.deviations : m_curve.points;
    const auto place = std::find_if(list.begin(), list.end(), [note](const core_models::NoteValue& p) { return p.note == note; });
    if (place == list.end()) return;
    bool ok = false;
    const QString unit = m_spec.unit.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(m_spec.unit);
    const QString text = lumi::ui::askText(this, tr("Set value"),
                                             tr("Value at %1%2, %3 to %4:").arg(toneName(note), unit, shortNumber(m_spec.from), shortNumber(m_spec.to)),
                                             QString::number(place->value, 'g', 6), &ok);
    if (!ok) return;
    const double value = QString(text).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    if (!ok || !std::isfinite(value)) return;
    if (own)
        (void)setOwn(note, value);
    else
        (void)insertPoint(note, value);
}

void CoreCurveEditor::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_spec.editable) return;
    m_drag = handleAt(event->position());
    m_moved = false;
    if (m_drag.note >= 0) setCursor(Qt::ClosedHandCursor);
    event->accept();
}

void CoreCurveEditor::mouseMoveEvent(QMouseEvent* event)
{
    m_cursor = noteAt(event->position().x());
    if (m_drag.note < 0)
    {
        setCursor(m_spec.editable && handleAt(event->position()).note >= 0 ? Qt::OpenHandCursor
                                                                               : (m_spec.editable ? Qt::CrossCursor : Qt::ArrowCursor));
        update();
        return;
    }
    const double value = valueAtPlace(event->position().y());
    std::vector<core_models::NoteValue>& list = m_drag.own ? m_curve.deviations : m_curve.points;
    const auto place = search(list, m_drag.note);
    if (place == list.end()) return;
    place->value = value;
    if (!m_drag.own && !(event->modifiers() & Qt::ShiftModifier))
    {
        // up to next to the neighbours: the order of the points stays
        const int from = place == list.begin() ? m_spec.noteMin : std::max(m_spec.noteMin, std::prev(place)->note + 1);
        const int to = std::next(place) == list.end() ? m_spec.noteMax : std::min(m_spec.noteMax, std::next(place)->note - 1);
        if (from <= to) place->note = std::clamp(noteAt(event->position().x()), from, to);
        m_drag.note = place->note;
    }
    m_moved = true;
    update();
}

void CoreCurveEditor::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_drag.note < 0) return;
    m_drag = Handle{};
    setCursor(Qt::OpenHandCursor);
    if (m_moved) notify();
    m_moved = false;
}

void CoreCurveEditor::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_spec.editable) return;
    m_drag = Handle{};
    if (handleAt(event->position()).note >= 0) return;
    (void)insertPoint(noteAt(event->position().x()), valueAtPlace(event->position().y()));
}

void CoreCurveEditor::contextMenuEvent(QContextMenuEvent* event)
{
    if (!m_spec.editable) return;
    const QPointF where = event->pos();
    const Handle grip = handleAt(where);
    const int note = grip.note >= 0 ? grip.note : noteAt(where.x());
    const double value = valueAtPlace(where.y());
    const bool hasOwn = search(m_curve.deviations, note) != m_curve.deviations.end();
    QMenu menu(this);
    if (grip.note >= 0)
        connect(menu.addAction(tr("Set value...")), &QAction::triggered, this, [this, grip] { askValue(grip.note, grip.own); });
    if (grip.note >= 0 && !grip.own)
    {
        QAction* path = menu.addAction(tr("Remove point at %1").arg(toneName(note)));
        path->setEnabled(m_curve.points.size() > 1);
        connect(path, &QAction::triggered, this, [this, note] { (void)removePoint(note); });
    }
    if (hasOwn)
        connect(menu.addAction(tr("Take back the own value of %1").arg(toneName(note))), &QAction::triggered, this,
                [this, note] { (void)removeOwn(note); });
    else
        connect(menu.addAction(tr("Give %1 its own value").arg(toneName(note))), &QAction::triggered, this,
                [this, note, value] { (void)setOwn(note, value); });
    lumi::ui::showMenu(menu, event->globalPos());
}

void CoreCurveEditor::leaveEvent(QEvent* /*event*/)
{
    m_cursor = -1;
    update();
}

void CoreCurveEditor::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF f = field();
    const QColor weak = palette().color(QPalette::PlaceholderText);
    p.fillRect(f, palette().color(QPalette::Base));
    // --- one line per octave at the C, three values on the left
    p.setFont(font());
    for (int note = m_spec.noteMin; note <= m_spec.noteMax; ++note)
    {
        if (note % 12 != 0) continue;
        const double x = placeOf(note, m_bottom).x();
        p.setPen(QPen(palette().color(QPalette::Mid), 1.0));
        p.drawLine(QPointF(x, f.top()), QPointF(x, f.bottom()));
        p.setPen(weak);
        p.drawText(QRectF(x - 20.0, f.bottom() + 2.0, 40.0, kBottom - 2.0), Qt::AlignHCenter | Qt::AlignTop, toneName(note));
    }
    for (const double u : {0.0, 0.5, 1.0})
    {
        const double y = f.bottom() - u * f.height();
        p.setPen(QPen(palette().color(QPalette::Mid), 1.0, Qt::DotLine));
        p.drawLine(QPointF(f.left(), y), QPointF(f.right(), y));
        p.setPen(weak);
        p.drawText(QRectF(0.0, y - 8.0, kLeft - 5.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, shortNumber(valueAtPlace(y)));
    }
    // --- the second curve (CK2 a): pale, between its smallest and largest value over eight tenths of the height
    if (!m_comparison.points.empty())
    {
        std::vector<double> values;
        for (int note = m_spec.noteMin; note <= m_spec.noteMax; ++note)
        {
            const double w = core_models::valueAtNote(m_comparison, note, m_comparisonScale);
            values.push_back(m_comparisonScale == core_models::Scale::Logarithmic && w > 0.0 ? std::log(w) : w);
        }
        const auto [tiny, large] = std::minmax_element(values.begin(), values.end());
        const double bottom = *tiny, span = *large - *tiny;
        QPainterPath pale;
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const double u = span > 0.0 ? 0.1 + 0.8 * (values[i] - bottom) / span : 0.5;
            const QPointF place(placeOf(m_spec.noteMin + static_cast<int>(i), m_bottom).x(), f.bottom() - u * f.height());
            if (i == 0)
                pale.moveTo(place);
            else
                pale.lineTo(place);
        }
        p.setPen(QPen(weak, 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawPath(pale);
        p.drawText(f.adjusted(6.0, 3.0, -6.0, 0.0), Qt::AlignLeft | Qt::AlignTop, tr("Dashed: %1 (own scale)").arg(m_comparisonTitle));
    }
    if (m_curve.points.empty()) return;
    // --- the curve without the own values, the points, the own values as diamonds
    core_models::Curve without = m_curve;
    without.deviations.clear();
    QPainterPath path;
    for (int note = m_spec.noteMin; note <= m_spec.noteMax; ++note)
    {
        const QPointF place = placeOf(note, core_models::valueAtNote(without, note, m_spec.scale));
        if (note == m_spec.noteMin)
            path.moveTo(place);
        else
            path.lineTo(place);
    }
    p.save();
    p.setClipRect(f.adjusted(-6.0, -6.0, 6.0, 6.0));
    p.setPen(QPen(palette().color(QPalette::Highlight), 2.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.setPen(QPen(palette().color(QPalette::WindowText), 1.5));
    p.setBrush(m_spec.editable ? palette().color(QPalette::Highlight) : palette().color(QPalette::Mid));
    for (const core_models::NoteValue& q : m_curve.points)
        if (q.note >= m_spec.noteMin && q.note <= m_spec.noteMax) p.drawEllipse(placeOf(q.note, q.value), 4.5, 4.5);
    p.setBrush(QColor(240, 170, 60));
    for (const core_models::NoteValue& q : m_curve.deviations)
    {
        if (q.note < m_spec.noteMin || q.note > m_spec.noteMax) continue;
        const QPointF o = placeOf(q.note, q.value);
        p.drawPolygon(QPolygonF({o + QPointF(0, -6), o + QPointF(6, 0), o + QPointF(0, 6), o + QPointF(-6, 0)}));
    }
    p.restore();
    // --- the key under the cursor with its value
    const int note = m_drag.note >= 0 ? m_drag.note : m_cursor;
    if (note >= 0)
    {
        const double value = core_models::valueAtNote(m_curve, note, m_spec.scale);
        const QString text = QStringLiteral("%1 (%2): %3%4").arg(toneName(note)).arg(note).arg(shortNumber(value), m_spec.unit.isEmpty() ? QString() : QLatin1Char(' ') + m_spec.unit);
        p.setPen(palette().color(QPalette::Text));
        p.drawText(f.adjusted(6.0, 3.0, -6.0, 0.0), Qt::AlignRight | Qt::AlignTop, text);
    }
}

}  // namespace lumi::loop
