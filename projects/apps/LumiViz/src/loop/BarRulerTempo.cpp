/**
 * @file TaktachseTempo.cpp
 * @brief Loop: die Tempo-Zeile der Taktachse (Loop_Konzept §4q; Spielweisen_Konzept SPT-5;
 *        Entscheide Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * Die Kopfzeile unter dem Lineal. Gezeichnet: die Vorgabe (Feld BPM) grau gestrichelt bis
 * zum ersten Punkt, die Rampen als Kurve nach der Tempoachse, ein Sprung als senkrechter
 * Strich, nach dem letzten Punkt sein Tempo gepunktet, an jedem Punkt die Zahl. Bedient wie
 * die Spuren im Instrument-Editor (SPT-2); das q einer Rampe im Menue.
 */
#include "loop/BarRuler.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue, fuehreDialogAus: in Tests abfragbar

#include <QActionGroup>
#include <QContextMenuEvent>
#include <QInputDialog>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

#include <algorithm>
#include <array>
#include <cmath>

namespace lumi::loop
{

namespace
{

constexpr int kTempoSnap = 5;      ///< so weit daneben greift die Maus einen Punkt
constexpr int kTempoMargin = 4;      ///< frei oben und unten in der Zeile
const QColor kTempoColor(150, 95, 225);  ///< violett (Skizze SK-T1 a)

/// Die Zahl eines Tempos: ganz ohne Nachkomma, sonst eine Stelle.
QString tempoNumber(double bpm)
{
    return bpm == std::round(bpm) ? QString::number(bpm, 'f', 0) : QString::number(bpm, 'f', 1);
}

}  // namespace

QRect BarRuler::tempoRectangle() const
{
    return {headerWidth(), zeileOben(-1), std::max(0, width() - headerWidth()), zeileHoch(-1)};
}

TempoRange BarRuler::currentTempoRange() const
{
    return tempoRange(m_loop.bpm, m_loop.tempo);
}

int BarRuler::yOfTempo(double bpm) const
{
    const QRect r = tempoRectangle();
    const TempoRange b = currentTempoRange();
    const double share = b.top > b.bottom ? std::clamp((bpm - b.bottom) / (b.top - b.bottom), 0.0, 1.0) : 0.5;
    return r.top() + r.height() - kTempoMargin - static_cast<int>(std::lround(share * (r.height() - 2 * kTempoMargin)));
}

double BarRuler::tempoAtY(int y) const
{
    const QRect r = tempoRectangle();
    const TempoRange b = currentTempoRange();
    const int span = std::max(1, r.height() - 2 * kTempoMargin);
    const double share = std::clamp(static_cast<double>(r.top() + r.height() - kTempoMargin - y) / span, 0.0, 1.0);
    return std::clamp(std::round(b.bottom + share * (b.top - b.bottom)), b.bottom, b.top);
}

double BarRuler::tempoPositionAt(int x, bool free) const
{
    const int perBar = std::max(1, m_loop.stepsPerBar());
    const double position = static_cast<double>(stelleVon(x)) * perBar / static_cast<double>(kTicksPerBar);
    return std::max(0.0, free ? std::round(position * 100.0) / 100.0 : std::round(position));
}

int BarRuler::xOfTempoPosition(double step) const
{
    const int perBar = std::max(1, m_loop.stepsPerBar());
    return xVon(std::llround(step / perBar * static_cast<double>(kTicksPerBar)));
}

int BarRuler::tempoPointAt(QPoint place) const
{
    if (!m_loaded || zeileBei(place.y()) != -1 || place.x() < headerWidth()) return -1;
    int best = -1;
    int distance = kTempoSnap + 1;
    for (int i = 0; i < static_cast<int>(m_loop.tempo.size()); ++i)
    {
        const TempoPoint& p = m_loop.tempo[static_cast<std::size_t>(i)];
        const int d = std::max(std::abs(place.x() - xOfTempoPosition(p.position)), std::abs(place.y() - yOfTempo(p.bpm)));
        if (d < distance)
        {
            distance = d;
            best = i;
        }
    }
    return best;
}

int BarRuler::tempoLineAt(QPoint place) const
{
    if (!m_loaded || zeileBei(place.y()) != -1 || place.x() < headerWidth()) return -1;
    const std::vector<TempoPoint>& points = m_loop.tempo;
    for (std::size_t i = 0; i + 1 < points.size(); ++i)
    {
        if (points[i + 1].position != points[i].position) continue;
        // der senkrechte Strich zwischen den Griffen, ohne die Griffe selbst
        const int a = yOfTempo(points[i].bpm);
        const int b = yOfTempo(points[i + 1].bpm);
        if (std::abs(place.x() - xOfTempoPosition(points[i].position)) <= 3 && place.y() >= std::min(a, b) + 4 &&
            place.y() <= std::max(a, b) - 4)
            return static_cast<int>(i);
    }
    return -1;
}

QString BarRuler::tempoGesture(QPoint place) const
{
    if (!m_loaded || zeileBei(place.y()) != -1 || place.x() < headerWidth()) return {};
    if (const int point = tempoPointAt(place); point >= 0)
    {
        const TempoPoint& p = m_loop.tempo[static_cast<std::size_t>(point)];
        return inTempoJump(m_loop.tempo, static_cast<std::size_t>(point))
                   ? tr("Tempo %1 BPM — drag up or down: this side of the jump · Double-click: type it · Right-click: delete")
                         .arg(tempoNumber(p.bpm))
                   : tr("Tempo %1 BPM — drag: move the point · Shift+click: make it a jump · Double-click: type the tempo · "
                        "Right-click: delete, ramp shape")
                         .arg(tempoNumber(p.bpm));
    }
    if (tempoLineAt(place) >= 0) return tr("Drag sideways: move the jump");
    return tr("Click: add a tempo point here (Alt: off the grid) · Right-click: Clear tempo");
}

bool BarRuler::reportTempo(Loop fresh, const QString& was)
{
    sanitizeTempo(fresh.tempo, kBpmMin, kBpmMax);
    if (fresh.tempo == m_loop.tempo) return false;
    apply(fresh, m_channel, m_clip, was);
    return true;
}

bool BarRuler::setTempoPoint(TempoPoint point)
{
    Loop fresh = m_loop;
    if (placeTempoPoint(fresh.tempo, point) < 0) return false;
    return reportTempo(std::move(fresh), tr("Add tempo point"));
}

bool BarRuler::setTempoJump(int index, double bpm)
{
    Loop fresh = m_loop;
    const int second = placeTempoJump(fresh.tempo, index);
    if (second < 0) return false;
    fresh.tempo[static_cast<std::size_t>(second)].bpm = bpm;
    return reportTempo(std::move(fresh), tr("Add tempo jump"));
}

bool BarRuler::setTempoValue(int index, double bpm)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    Loop fresh = m_loop;
    fresh.tempo[static_cast<std::size_t>(index)].bpm = bpm;
    return reportTempo(std::move(fresh), tr("Change tempo point"));
}

bool BarRuler::setTempoShape(int index, int q)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    Loop fresh = m_loop;
    fresh.tempo[static_cast<std::size_t>(index)].q = std::clamp(q, kTempoQMin, kTempoQMax);
    return reportTempo(std::move(fresh), tr("Change ramp shape"));
}

bool BarRuler::deleteTempoPoint(int index)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    // an einem Sprung nur diese Seite: der andere Punkt bleibt, dort laeuft die Spur wieder als Linie
    Loop fresh = m_loop;
    fresh.tempo.erase(fresh.tempo.begin() + index);
    return reportTempo(std::move(fresh), tr("Delete tempo point"));
}

bool BarRuler::clearTempo()
{
    if (m_loop.tempo.empty()) return false;
    Loop fresh = m_loop;
    fresh.tempo.clear();
    return reportTempo(std::move(fresh), tr("Clear tempo"));
}

void BarRuler::pressTempo(QPoint place, Qt::KeyboardModifiers keys)
{
    m_beforeDrag = m_loop;
    std::vector<TempoPoint>& points = m_loop.tempo;
    m_tempoNew = false;
    m_tempoJumpNew = false;
    Handle grip = Handle::Tempo;
    int index = tempoPointAt(place);
    if (index >= 0)
    {
        const bool jump = inTempoJump(points, static_cast<std::size_t>(index));
        if ((keys & Qt::ShiftModifier) != 0 && !jump)
        {
            // Shift+Klick (§4q): zwei Punkte an derselben Stelle; gezogen wird der zweite, nur senkrecht
            index = placeTempoJump(points, index);
            m_tempoJumpNew = index >= 0;
            grip = Handle::TempoHandle;
        }
        else if (jump)
            grip = Handle::TempoHandle;
    }
    else if (const int tick = tempoLineAt(place); tick >= 0)
    {
        index = tick;
        grip = Handle::TempoLine;
    }
    else
    {
        // ein neuer Punkt mit dem Tempo der Linie an dieser Stelle, sofort ziehbar (§4q)
        const double position = tempoPositionAt(place.x(), (keys & Qt::AltModifier) != 0);
        index = placeTempoPoint(points, TempoPoint{position, m_loop.timeline().bpmAt(position), kDefaultTempoQ});
        m_tempoNew = true;
    }
    if (index < 0)
    {
        m_loop = m_beforeDrag;
        return;
    }
    m_handle = grip;
    m_tempoIndex = index;
    m_dragRunning = false;
    m_dragStart = place;
    setCursor(grip == Handle::TempoLine ? Qt::SizeHorCursor : Qt::ClosedHandCursor);
    update();
}

void BarRuler::dragTempo(QPoint place, bool free)
{
    std::vector<TempoPoint>& points = m_loop.tempo;
    if (m_tempoIndex < 0 || m_tempoIndex >= static_cast<int>(points.size())) return;
    const auto i = static_cast<std::size_t>(m_tempoIndex);
    // ein Griff eines Sprungs nur senkrecht; der Strich beide Punkte waagrecht; sonst Stelle und
    // Tempo — zwischen den Nachbarn, die Reihenfolge bleibt
    const bool tick = m_handle == Handle::TempoLine && i + 1 < points.size();
    const std::size_t last = tick ? i + 1 : i;
    if (m_handle != Handle::TempoHandle)
    {
        const double before = i > 0 ? points[i - 1].position : -1.0;
        const double after = last + 1 < points.size()
                                  ? points[last + 1].position
                                  : static_cast<double>(displayBars(m_loop)) * std::max(1, m_loop.stepsPerBar());
        const double position = tempoPositionAt(place.x(), free);
        if (position > before && position < after)
            for (std::size_t k = i; k <= last; ++k) points[k].position = position;
    }
    if (!tick) points[i].bpm = tempoAtY(place.y());
    m_dragRunning = true;
    update();
    Q_EMIT hint(tr("Tempo %1 BPM").arg(tempoNumber(points[i].bpm)));
}

void BarRuler::askTempoValue(int index)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return;
    QInputDialog dialog(this);
    dialog.setObjectName(QStringLiteral("loopTempoValueDialog"));
    dialog.setWindowTitle(tr("Tempo"));
    dialog.setLabelText(tr("Tempo in BPM"));
    dialog.setInputMode(QInputDialog::DoubleInput);
    dialog.setDoubleRange(kBpmMin, kBpmMax);
    dialog.setDoubleDecimals(1);
    dialog.setDoubleValue(m_loop.tempo[static_cast<std::size_t>(index)].bpm);
    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    (void)setTempoValue(index, dialog.doubleValue());
}

bool BarRuler::tempoMenu(const QContextMenuEvent& event)
{
    const QPoint place = event.pos();
    if (!m_loaded || zeileBei(place.y()) != -1) return false;
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("loopTempoMenu"));
    const int point = place.x() >= headerWidth() ? tempoPointAt(place) : -1;
    if (point >= 0)
    {
        menu.addAction(tr("Delete point"), this, [this, point] { (void)deleteTempoPoint(point); });
        // TP1-1 a: die Kruemmung der Rampe, die hier beginnt — 1, 2, 3, Vorgabe 3
        QMenu* form = menu.addMenu(tr("Ramp shape"));
        form->setObjectName(QStringLiteral("loopTempoShapeMenu"));
        auto* group = new QActionGroup(form);
        const int now = m_loop.tempo[static_cast<std::size_t>(point)].q;
        const std::array<QString, 3> names = {tr("1 — even over the steps"), tr("2 — even in time"),
                                              tr("3 — as players do (default)")};
        for (int q = kTempoQMin; q <= kTempoQMax; ++q)
        {
            QAction* a = form->addAction(names[static_cast<std::size_t>(q - kTempoQMin)]);
            a->setCheckable(true);
            a->setChecked(q == now);
            group->addAction(a);
            connect(a, &QAction::triggered, this, [this, point, q] { (void)setTempoShape(point, q); });
        }
        form->setEnabled(beginsTempoRamp(m_loop.tempo, static_cast<std::size_t>(point)));
        menu.addSeparator();
    }
    QAction* clearAction = menu.addAction(tr("Clear tempo"), this, [this] { (void)clearTempo(); });
    clearAction->setEnabled(!m_loop.tempo.empty());
    lumi::ui::zeigeMenue(menu, event.globalPos());
    return true;
}

void BarRuler::drawTempo(QPainter& p)
{
    const int top = zeileOben(-1);
    const int high = zeileHoch(-1);
    if (top + high < kLinealHoehe || top > height()) return;  // aus dem Fenster gerollt
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    QColor soft = text;
    soft.setAlpha(130);
    QColor line = text;
    line.setAlpha(50);
    const Flaechen excerpts = flaechen();
    const QRect row(0, top, width(), high);

    // --- die Zeile und ihr Kopf: „Tempo“, der Wertebereich, die Vorgabe aus dem Feld
    p.setClipRect(excerpts.zeilen.intersected(row));
    QColor reason = kTempoColor;  // ein Hauch der Farbe der Spur, auf hellem wie dunklem Grund
    reason.setAlpha(22);
    p.fillRect(row, reason);
    p.setPen(line);
    p.drawLine(0, top + high, width(), top + high);
    const TempoRange range = currentTempoRange();
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    const QFontMetrics mass(tiny);
    const int lineHeight = mass.height();
    const QRect header(8, top + 2, headerWidth() - 12, high - 4);
    QFont bold = font();
    bold.setBold(true);
    p.setFont(bold);
    p.setPen(text);
    if (namePasst(high)) p.drawText(header, Qt::AlignLeft | Qt::AlignTop, tr("Tempo"));
    p.setFont(tiny);
    p.setPen(soft);
    if (high >= 3 * lineHeight + 4)
    {
        p.drawText(header.adjusted(0, lineHeight + 2, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                   tr("%1 – %2 BPM").arg(tempoNumber(std::round(range.bottom))).arg(tempoNumber(std::round(range.top))));
        p.drawText(header.adjusted(0, 2 * lineHeight + 2, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                   tr("♩ = %1 from BPM").arg(tempoNumber(m_loop.bpm)));
    }

    // --- die Spur rechts der Namensspalte
    const QRect r = tempoRectangle();
    p.setClipRect(excerpts.zeilenZeit.intersected(row));
    const int left = std::max(r.left(), xVon(0));
    const int right = std::min(width(), xOfBar(displayBars(m_loop)));
    const std::vector<TempoPoint>& points = m_loop.tempo;
    // die Vorgabe grau gestrichelt bis zum ersten Punkt, beschriftet (§4q)
    {
        const int y = yOfTempo(m_loop.bpm);
        const int to = points.empty() ? right : xOfTempoPosition(points.front().position);
        QPen tick(soft, 1.2);
        tick.setStyle(Qt::DashLine);
        p.setPen(tick);
        p.drawLine(xVon(0), y, to, y);
        if (points.empty() || to - left > 70)
        {
            p.setPen(soft);
            const QRect field(left + 4, y <= top + high / 2 ? y + 1 : y - lineHeight - 1, 220, lineHeight);
            p.drawText(field, Qt::AlignLeft | Qt::AlignVCenter, tr("%1 (BPM)").arg(tempoNumber(m_loop.bpm)));
        }
    }
    if (!points.empty())
    {
        const TempoMap tempoMap = m_loop.timeline();
        const int perBar = std::max(1, m_loop.stepsPerBar());
        const auto positionOfX = [&](int x) {
            return static_cast<double>(stelleVon(x)) * perBar / static_cast<double>(kTicksPerBar);
        };
        // die Kurve mit Bruchteilen eines Pixels — auf ganze Pixel gerundet wird eine flache Rampe treppig
        const QRect rz = tempoRectangle();
        const TempoRange b = currentTempoRange();
        const auto yFine = [&](double bpm) {
            const double share = b.top > b.bottom ? std::clamp((bpm - b.bottom) / (b.top - b.bottom), 0.0, 1.0) : 0.5;
            return rz.top() + rz.height() - kTempoMargin - share * (rz.height() - 2 * kTempoMargin);
        };
        // die Rampen als Kurve nach der Tempoachse, ein Sprung als senkrechter Strich
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            const int xa = xOfTempoPosition(points[i].position);
            const int xb = xOfTempoPosition(points[i + 1].position);
            if (points[i + 1].position == points[i].position)
            {
                p.setPen(QPen(kTempoColor, 2.5));
                p.drawLine(xa, yOfTempo(points[i].bpm), xa, yOfTempo(points[i + 1].bpm));
                continue;
            }
            if (xb < r.left() || xa > width()) continue;
            QPainterPath filePath;
            filePath.moveTo(xa, yFine(points[i].bpm));
            for (int x = std::max(xa + 2, r.left()); x < std::min(xb, width() + 2); x += 2)
                filePath.lineTo(x, yFine(tempoMap.bpmAt(std::clamp(positionOfX(x), points[i].position, points[i + 1].position))));
            filePath.lineTo(xb, yFine(points[i + 1].bpm));
            p.setPen(QPen(kTempoColor, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawPath(filePath);
        }
        // nach dem letzten Punkt sein Tempo bis zum Ende, gepunktet
        QPen end(kTempoColor, 1.5);
        end.setStyle(Qt::DotLine);
        p.setPen(end);
        const int yEnd = yOfTempo(points.back().bpm);
        p.drawLine(xOfTempoPosition(points.back().position), yEnd, right, yEnd);
        // die Punkte mit ihrer Zahl; der gezogene hell
        const bool isDragging = m_handle == Handle::Tempo || m_handle == Handle::TempoHandle || m_handle == Handle::TempoLine;
        p.setFont(tiny);
        for (int i = 0; i < static_cast<int>(points.size()); ++i)
        {
            const TempoPoint& point = points[static_cast<std::size_t>(i)];
            const int x = xOfTempoPosition(point.position);
            const int y = yOfTempo(point.bpm);
            const bool dragged =
                isDragging && (m_tempoIndex == i || (m_handle == Handle::TempoLine && m_tempoIndex + 1 == i));
            p.setPen(kTempoColor);
            p.setBrush(dragged ? QBrush(text) : QBrush(kTempoColor));
            p.drawEllipse(QPoint(x, y), 3, 3);
            p.setBrush(Qt::NoBrush);
            // die Zahl einmal je Hoehe: hat der Punkt davor dasselbe Tempo, steht sie dort schon
            if (i > 0 && points[static_cast<std::size_t>(i - 1)].bpm == point.bpm && !dragged) continue;
            // an einem Sprung die Zahl rechts des zweiten, links des ersten
            const bool jump = inTempoJump(points, static_cast<std::size_t>(i));
            const bool second = jump && i > 0 && points[static_cast<std::size_t>(i - 1)].position == point.position;
            const QString number = tempoNumber(point.bpm);
            const int labelWidth = mass.horizontalAdvance(number) + 2;
            const int zx = jump ? (second ? x + 5 : x - 5 - labelWidth) : x - labelWidth / 2;
            const int zy = jump ? y - lineHeight / 2 : (y - lineHeight - 4 >= top ? y - lineHeight - 4 : y + 5);
            p.setPen(text);
            p.drawText(QRect(zx, zy, labelWidth, lineHeight), Qt::AlignCenter, number);
        }
    }
    p.setFont(font());
    p.setClipping(false);
}

}  // namespace lumi::loop
