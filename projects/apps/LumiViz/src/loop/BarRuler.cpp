/**
 * @file BarRuler.cpp
 * @brief Loop: the timeline of the Loop panel
 */

#include "loop/BarRuler.hpp"

#include "UI/widgets/ColorSeries.hpp"  // the same color series as the channels of the composer (S128, N1 b)
#include "loop/Editing.hpp"
#include "loop/Bounce.hpp"  // Stage 15k-2

#include <QAction>
#include <QContextMenuEvent>
#include <QHelpEvent>
#include <QInputDialog>

#include "UI/widgets/OperationHelp.hpp"  // showMenu, askText: can be queried in tests
#include "loop/Instrument.hpp"           // ownName
#include "loop/Kit.hpp"                  // soundFile (stage 15e)
#include "loop/Sample.hpp"
#include "loop/SamplePrompt.hpp"          // S2 a for the new wave clip
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPolygonF>
#include <QSettings>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// This close to an edge of the clip the mouse grabs the edge instead of the clip.
constexpr int kEdgeProximity = 6;
const char* const kWaveFolder = "loop/newWaveClipFolder";  ///< where New wave clip... was last (stage 15e)

/// Distance of the ticks on the ruler, in MIDI ticks: the smallest number of whole bars
/// at which the labels do not collide (48 pixels).
std::int64_t tickSpacing(double ticksJePixel)
{
    static constexpr std::array<int, 9> kSteps = {1, 2, 4, 8, 16, 32, 64, 128, 256};
    if (ticksJePixel <= 0.0) return BarRuler::kTicksPerBar;
    for (const int bars : kSteps)
        if (static_cast<double>(bars * BarRuler::kTicksPerBar) / ticksJePixel >= 48.0)
            return bars * BarRuler::kTicksPerBar;
    return kSteps.back() * BarRuler::kTicksPerBar;
}

/// The nearest whole bar to a position in ticks (also before the start).
int nextBar(std::int64_t ticks)
{
    return static_cast<int>(std::floor(static_cast<double>(ticks) / BarRuler::kTicksPerBar + 0.5));
}

}  // namespace

BarRuler::BarRuler(QWidget* parent) : lumi::ui::Achse(1, kFinestTicksPerPixel, parent)
{
    setObjectName(QStringLiteral("loopTaktachse"));
    setzeKopfAnteil(kTempoShare);  // SPT-5: the header row is the tempo row
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);  // it scrolls itself
    setFocusPolicy(Qt::StrongFocus);                                // Del and Esc
    setMouseTracking(true);                                         // the cursor at the edges of the clips
}

int BarRuler::displayBars(const Loop& loop)
{
    // Margin after the end: otherwise nothing could be dragged beyond
    // the end. An empty loop shows 16 bars.
    const int bars = loop.passBars();
    return std::max(16, bars + std::max(4, bars / 4));
}

void BarRuler::setLoop(const Loop& loop, bool loaded)
{
    m_loop = loop;
    m_loaded = loaded;
    m_handle = Handle::None;
    m_dragRunning = false;
    setzeLaenge(loaded ? displayBars(loop) * kTicksPerBar : 0);
    m_channel = -1;
    m_clip = -1;
    m_group.clear();
    m_frame = {};
    beginneNeu();
    updateGeometry();
    passeRollenAn();
    update();
    Q_EMIT selectionChanged();
}

void BarRuler::showEdited(const Loop& loop)
{
    m_handle = Handle::None;
    m_dragRunning = false;
    m_loop = loop;
    setzeLaenge(displayBars(loop) * kTicksPerBar);
    m_frame = {};
    sanitizeGroup();  // what no longer exists is dropped from the marks
    updateGeometry();
    passeRollenAn();
    update();
    Q_EMIT selectionChanged();  // even with the same selection: the clip may have new bars
}

ClipPlace BarRuler::placeOf(int channel, int clip) const
{
    if (channel < 0 || channel >= static_cast<int>(m_loop.channels.size())) return {};
    const auto& clips = m_loop.channels[static_cast<std::size_t>(channel)].clips;
    if (clip < 0 || clip >= static_cast<int>(clips.size())) return {};
    return {channel, clips[static_cast<std::size_t>(clip)].startBar};
}

void BarRuler::sanitizeGroup()
{
    if (m_group.size() <= 1)
    {
        // a single clip: the mark follows the clicked one
        m_group.clear();
        if (selection() != nullptr)
            m_group.push_back(placeOf(m_channel, m_clip));
        else
        {
            m_channel = -1;
            m_clip = -1;
        }
        return;
    }
    std::vector<ClipPlace> existing;
    for (const ClipPlace& place : m_group)
        if (findClip(m_loop, place) >= 0 && std::find(existing.begin(), existing.end(), place) == existing.end())
            existing.push_back(place);
    m_group = std::move(existing);
    // the clicked one is among the marked ones — otherwise it becomes the first of them
    if (selection() == nullptr ||
        std::find(m_group.begin(), m_group.end(), placeOf(m_channel, m_clip)) == m_group.end())
    {
        m_channel = m_group.empty() ? -1 : m_group.front().channel;
        m_clip = m_group.empty() ? -1 : findClip(m_loop, m_group.front());
    }
}

bool BarRuler::isMarked(int channel, int clip) const
{
    if (channel < 0 || clip < 0) return false;
    const ClipPlace place = placeOf(channel, clip);
    return place.channel >= 0 && std::find(m_group.begin(), m_group.end(), place) != m_group.end();
}

void BarRuler::toggleMark(int channel, int clip)
{
    const ClipPlace place = placeOf(channel, clip);
    if (place.channel < 0) return;
    const auto slot = std::find(m_group.begin(), m_group.end(), place);
    if (slot == m_group.end())
    {
        m_group.push_back(place);
        m_channel = channel;
        m_clip = clip;
    }
    else
    {
        m_group.erase(slot);
        // the clicked one is now the one added last that is still marked
        m_channel = m_group.empty() ? -1 : m_group.back().channel;
        m_clip = m_group.empty() ? -1 : findClip(m_loop, m_group.back());
    }
    update();
    Q_EMIT selectionChanged();
}

void BarRuler::mark(const std::vector<ClipPlace>& places)
{
    m_group.clear();
    for (const ClipPlace& place : places)
        if (findClip(m_loop, place) >= 0 && std::find(m_group.begin(), m_group.end(), place) == m_group.end())
            m_group.push_back(place);
    m_channel = m_group.empty() ? -1 : m_group.front().channel;
    m_clip = m_group.empty() ? -1 : findClip(m_loop, m_group.front());
    update();
    Q_EMIT selectionChanged();
}

void BarRuler::markAll()
{
    std::vector<ClipPlace> all;
    for (int k = 0; k < static_cast<int>(m_loop.channels.size()); ++k)
        for (const LoopClip& clip : m_loop.channels[static_cast<std::size_t>(k)].clips)
            all.push_back({k, clip.startBar});
    mark(all);
}

std::vector<ClipPlace> BarRuler::clipsIm(const QRect& frame) const
{
    std::vector<ClipPlace> matches;
    for (int k = 0; k < static_cast<int>(m_loop.channels.size()); ++k)
    {
        const auto& clips = m_loop.channels[static_cast<std::size_t>(k)].clips;
        for (int c = 0; c < static_cast<int>(clips.size()); ++c)
            if (clipRectangle(k, c).intersects(frame))
                matches.push_back({k, clips[static_cast<std::size_t>(c)].startBar});
    }
    return matches;
}

void BarRuler::setPlaying(bool isPlaying)
{
    if (isPlaying == m_playing) return;
    m_playing = isPlaying;
    update();
}

void BarRuler::setPositionSteps(double steps)
{
    const int perBar = std::max(1, m_loop.stepsPerBar());
    setStelle(static_cast<std::int64_t>(steps / perBar * static_cast<double>(kTicksPerBar)));
}

void BarRuler::setSecondaryPositionSteps(std::vector<double> steps)
{
    if (steps == m_secondarySteps) return;
    m_secondarySteps = std::move(steps);
    update();
}

void BarRuler::setStartMarker(double steps)
{
    if (steps == m_startSteps) return;
    m_startSteps = steps;
    update();
}

int BarRuler::stepAtX(int x) const
{
    const int perBar = std::max(1, m_loop.stepsPerBar());
    const double steps = static_cast<double>(stelleVon(x)) * perBar / static_cast<double>(kTicksPerBar);
    return std::clamp(static_cast<int>(std::lround(steps)), 0, std::max(0, m_loop.passSteps()));
}

const LoopClip* BarRuler::selection() const
{
    if (m_channel < 0 || m_channel >= static_cast<int>(m_loop.channels.size())) return nullptr;
    const auto& clips = m_loop.channels[static_cast<std::size_t>(m_channel)].clips;
    if (m_clip < 0 || m_clip >= static_cast<int>(clips.size())) return nullptr;
    return &clips[static_cast<std::size_t>(m_clip)];
}

void BarRuler::select(int channel, int clip)
{
    if (channel == m_channel && clip == m_clip && m_group.size() <= 1) return;
    m_channel = channel;
    m_clip = clip;
    m_group.clear();  // only this one is left
    sanitizeGroup();
    update();
    Q_EMIT selectionChanged();
}

int BarRuler::rowCount() const
{
    return std::max<int>(2, static_cast<int>(m_loop.channels.size()) + 1);
}

int BarRuler::barAt(int x) const
{
    return static_cast<int>(stelleVon(x) / kTicksPerBar);
}

int BarRuler::channelAt(int y) const
{
    const int row = zeileBei(y);
    return row >= 0 && row < static_cast<int>(m_loop.channels.size()) ? row : -1;
}

QRect BarRuler::clipRectangle(int channel, int clip) const
{
    if (channel < 0 || channel >= static_cast<int>(m_loop.channels.size())) return {};
    const auto& clips = m_loop.channels[static_cast<std::size_t>(channel)].clips;
    if (clip < 0 || clip >= static_cast<int>(clips.size())) return {};
    const LoopClip& c = clips[static_cast<std::size_t>(clip)];
    const int left = xOfBar(c.startBar);
    const int right = xOfBar(c.startBar + m_loop.clipBars(c));
    return {left, zeileOben(channel) + 3, std::max(2, right - left), zeileHoch(channel) - 6};
}

QColor BarRuler::baseColor(const QString& pattern, bool an) const
{
    int nr = 0;
    for (std::size_t i = 0; i < m_loop.pattern.size(); ++i)
        if (m_loop.pattern[i].name == pattern) nr = static_cast<int>(i);
    // twelve tones: first the cool, then the warm series
    const int series = 2 * lumi::ui::kReihenFarben;
    const bool warm = nr % series >= lumi::ui::kReihenFarben;
    const std::int32_t rgb = lumi::ui::reihenFarbe(warm ? lumi::ui::Farbreihe::Warm : lumi::ui::Farbreihe::Kuehl,
                                                   nr % lumi::ui::kReihenFarben);
    QColor color = QColor::fromRgb(static_cast<QRgb>(rgb) | 0xFF000000u);
    if (!an) color = QColor::fromHsv(std::max(0, color.hue()), std::min(color.saturation(), 40), 110);
    return color;
}

// --- The expression on the clip (stage 28e; sketch §1a, SK8 a, SK13 a) -----------------

int BarRuler::yOfExpression(const QRect& clip, double value)
{
    // four pixels of margin at top and bottom: the line at 1 does not lie on the border
    const int span = std::max(1, clip.height() - 8);
    return clip.bottom() - 4 - static_cast<int>(std::lround(std::clamp(value, 0.0, 1.0) * span));
}

double BarRuler::expressionAt(const QRect& clip, int y)
{
    const int span = std::max(1, clip.height() - 8);
    const double value = static_cast<double>(clip.bottom() - 4 - y) / span;
    return std::clamp(std::round(value * 100.0) / 100.0, 0.0, 1.0);
}

double BarRuler::clipPositionAt(const LoopClip& clip, int x, bool free) const
{
    const double bars = static_cast<double>(stelleVon(x)) / kTicksPerBar - clip.startBar;
    return free ? std::round(bars * 100.0) / 100.0 : std::round(bars * 16.0) / 16.0;
}

int BarRuler::xOfClipPosition(const LoopClip& clip, double position) const
{
    return xVon(std::llround((clip.startBar + position) * static_cast<double>(kTicksPerBar)));
}

const ClipCurve* BarRuler::activeCurve() const
{
    return m_overlay.isEmpty() ? nullptr : clipCurve(m_overlay);
}

const ClipCurve& BarRuler::curveToEdit() const
{
    if (const ClipCurve* active = activeCurve()) return *active;
    return *clipCurve(expressionId());
}

void BarRuler::setOverlay(const QString& id)
{
    if (!id.isEmpty() && clipCurve(id) == nullptr) return;
    if (id == m_overlay) return;
    abortDrag();  // a running drag ends the way it started
    m_overlay = id;
    if (const ClipCurve* curve = activeCurve())
    {
        Q_EMIT hint(tr("%1 overlay — click in a clip to set or drag a point; %2 or Esc: back to the clips")
                           .arg(curve->name, QKeySequence(curve->key).toString()));
        m_hintExpression = true;
    }
    else
    {
        m_hintExpression = false;
        Q_EMIT hint(QString());
    }
    unsetCursor();
    update();
    Q_EMIT overlayChanged(m_overlay);
}

QRect BarRuler::overlayButton(int nr) const
{
    const auto& curves = clipCurves();
    if (nr < 0 || nr >= static_cast<int>(curves.size())) return {};
    const QFontMetrics mass = fontMetrics();
    int x = 8 + mass.horizontalAdvance(tr("Overlay")) + 6;
    for (int i = 0; i < nr; ++i) x += mass.horizontalAdvance(curves[static_cast<std::size_t>(i)].name) + 12 + 4;
    const QRect button(x, 3, mass.horizontalAdvance(curves[static_cast<std::size_t>(nr)].name) + 12, kLinealHoehe - 6);
    return button.right() <= headerWidth() - 4 ? button : QRect();
}

bool BarRuler::curveGrabbable(int channel, int clip) const
{
    // Stage 28g (Ü1 a): in the overlay every clip, otherwise none
    return activeCurve() != nullptr && !clipRectangle(channel, clip).isEmpty();
}

int BarRuler::expressionPointAt(int channel, int clip, QPoint place) const
{
    if (!curveGrabbable(channel, clip)) return -1;
    const ClipCurve& curve = curveToEdit();
    const LoopClip& c = m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
    const std::vector<LanePoint>& points = curve.read(c);
    const QRect r = clipRectangle(channel, clip);
    int best = -1;
    int distance = 6;
    for (int i = 0; i < static_cast<int>(points.size()); ++i)
    {
        const LanePoint& p = points[static_cast<std::size_t>(i)];
        const int d = std::max(std::abs(place.x() - xOfClipPosition(c, p.position)),
                               std::abs(place.y() - yOfExpression(r, curve.share(p.value))));
        if (d < distance)
        {
            distance = d;
            best = i;
        }
    }
    return best;
}

bool BarRuler::onExpression(int channel, int clip, QPoint place) const
{
    // Stage 28g (Ü1 a): in the overlay a click anywhere in the clip sets a point
    return curveGrabbable(channel, clip) && clipRectangle(channel, clip).contains(place);
}

int BarRuler::placeExpressionPoint(LoopClip& clip, LanePoint point) const
{
    std::vector<LanePoint>& points = curveToEdit().change(clip);
    const auto same = std::find_if(points.begin(), points.end(), [&](const LanePoint& p) { return p.position == point.position; });
    if (same != points.end())
    {
        same->value = point.value;  // one point per position: it replaces the old one
        return static_cast<int>(same - points.begin());
    }
    if (static_cast<int>(points.size()) >= kTimeLanePointsMax) return -1;
    const auto fresh = points.insert(
        std::upper_bound(points.begin(), points.end(), point, [](const LanePoint& a, const LanePoint& b) { return a.position < b.position; }),
        point);
    return static_cast<int>(fresh - points.begin());
}

bool BarRuler::setExpressionPoint(int channel, int clip, LanePoint point)
{
    if (clipRectangle(channel, clip).isEmpty()) return false;
    Loop fresh = m_loop;
    LoopClip& c = fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
    const ClipCurve& curve = curveToEdit();
    point.value = std::clamp(point.value, curve.minimum, curve.maximum);
    if (placeExpressionPoint(c, point) < 0 || fresh == m_loop) return false;
    apply(fresh, channel, clip, tr("Add %1 point").arg(curve.name.toLower()));
    return true;
}

bool BarRuler::deleteExpressionPoint(int channel, int clip, int index)
{
    if (clipRectangle(channel, clip).isEmpty()) return false;
    Loop fresh = m_loop;
    const ClipCurve& curve = curveToEdit();
    std::vector<LanePoint>& points = curve.change(fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)]);
    if (index < 0 || index >= static_cast<int>(points.size())) return false;
    points.erase(points.begin() + index);
    apply(fresh, channel, clip, tr("Delete %1 point").arg(curve.name.toLower()));
    return true;
}

bool BarRuler::clearExpression(int channel, int clip)
{
    if (clipRectangle(channel, clip).isEmpty()) return false;
    Loop fresh = m_loop;
    const ClipCurve& curve = curveToEdit();
    std::vector<LanePoint>& points = curve.change(fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)]);
    if (points.empty()) return false;
    points.clear();
    apply(fresh, channel, clip, tr("Clear %1").arg(curve.name.toLower()));
    return true;
}

void BarRuler::dragExpression(QPoint place, bool free)
{
    if (m_dragChannel < 0 || m_dragClip < 0) return;
    const ClipCurve& curve = curveToEdit();
    LoopClip& c = m_loop.channels[static_cast<std::size_t>(m_dragChannel)].clips[static_cast<std::size_t>(m_dragClip)];
    std::vector<LanePoint>& points = curve.change(c);
    if (m_expressionIndex < 0 || m_expressionIndex >= static_cast<int>(points.size())) return;
    // between the neighbors (one point per position, the order stays) and inside the clip
    const double before = m_expressionIndex > 0 ? points[static_cast<std::size_t>(m_expressionIndex - 1)].position : -1e9;
    const double after = m_expressionIndex + 1 < static_cast<int>(points.size())
                              ? points[static_cast<std::size_t>(m_expressionIndex + 1)].position
                              : 1e9;
    const double position = std::clamp(clipPositionAt(c, place.x(), free), 0.0, static_cast<double>(m_loop.clipBars(c)));
    LanePoint& p = points[static_cast<std::size_t>(m_expressionIndex)];
    if (position > before && position < after) p.position = position;
    p.value = curve.valueFromShare(expressionAt(clipRectangle(m_dragChannel, m_dragClip), place.y()));
    Q_EMIT hint(tr("%1 %2").arg(curve.name, curve.valueText(p.value)));
    update();
}

void BarRuler::drawExpression(QPainter& p, int channel, int clip, const QRect& r)
{
    const LoopClip& c = m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
    const ClipCurve& curve = curveToEdit();
    const std::vector<LanePoint>& points = curve.read(c);
    const bool grabbable = curveGrabbable(channel, clip);
    if (points.empty() && !grabbable) return;  // without a curve the clip draws nothing (the default)
    // Stage 28g (sketch S280): in the overlay strong and light blue on the gray clips, otherwise pale white
    const QColor pen = grabbable ? QColor(130, 200, 255) : QColor(255, 255, 255, 150);
    const double length = m_loop.clipBars(c);
    const auto yOf = [&](double value) { return yOfExpression(r, curve.share(value)); };
    const QRect inner = r.adjusted(1, 1, -1, -1);
    p.save();
    p.setClipRect(inner, Qt::IntersectClip);
    if (points.empty())
    {
        // without a curve: the line at the default, where one starts
        p.setPen(QPen(pen, 1.0, Qt::DashLine));
        const int y = yOf(curve.defaultValue);
        p.drawLine(r.left() + 2, y, r.right() - 2, y);
        if (r.height() >= 28)
        {
            QFont tiny = font();
            tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.5));
            p.setFont(tiny);
            p.drawText(QRect(r.left(), y + 1, r.width() - 6, 14), Qt::AlignRight | Qt::AlignTop,
                       tr("%1 %2").arg(curve.name).arg(curve.defaultValue));
            p.setFont(font());
        }
        p.restore();
        return;
    }
    // the curve: before the first point the default (SV1 a), after the last one its value — up to the end of the clip;
    // two points at one position are a jump (SV2 a)
    QPolygon line;
    line << QPoint(r.left(), yOf(curveAt(points, 0.0, curve.defaultValue)));
    if (points.front().position > 0.0 && points.front().position < length)
        line << QPoint(xOfClipPosition(c, points.front().position), yOf(curve.defaultValue));
    for (const LanePoint& point : points)
        if (point.position > 0.0 && point.position < length) line << QPoint(xOfClipPosition(c, point.position), yOf(point.value));
    line << QPoint(r.right(), yOf(curveAt(points, length, curve.defaultValue)));
    p.setPen(QPen(pen, grabbable ? 1.8 : 1.2));
    p.drawPolyline(line);
    p.restore();
    if (!grabbable) return;
    // the points; after the end (or before the start) pale — not audible (SK8 a)
    for (int i = 0; i < static_cast<int>(points.size()); ++i)
    {
        const LanePoint& point = points[static_cast<std::size_t>(i)];
        const bool audible = point.position >= 0.0 && point.position <= length;
        const bool dragged = m_handle == Handle::Expression && m_expressionIndex == i;
        QColor color = pen;
        color.setAlpha(audible ? 255 : 90);
        p.setPen(QPen(color, 1.0));
        p.setBrush(dragged ? QBrush(Qt::white) : QBrush(color));
        p.drawEllipse(QPoint(xOfClipPosition(c, point.position), yOf(point.value)), 4, 4);
    }
    p.setBrush(Qt::NoBrush);
}

void BarRuler::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));

    if (!m_loaded)
    {
        p.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        p.drawText(rect(), Qt::AlignCenter, tr("No loop loaded — New or Load..."));
        return;
    }

    const QColor text = pal.color(QPalette::Text);
    QColor line = text;
    line.setAlpha(50);
    const int channels = static_cast<int>(m_loop.channels.size());
    // the bottom edge of the row for a new channel (when scrolled it may lie above the border)
    const int bottom = std::max(kLinealHoehe, zeileOben(channels + 1));
    const Flaechen excerpts = flaechen();

    const std::int64_t step = tickSpacing(einheitJePixel());
    bool hasClips = false;
    for (const Channel& channel : m_loop.channels) hasClips = hasClips || !channel.clips.empty();
    const int xEnd = xOfBar(m_loop.passBars());

    // What runs vertically through ruler and rows is drawn in both
    // passes; the clipping lets only its own part through each time.
    const auto drawBackdrop = [&] {
        // --- the ticks of the ruler: each carries the number of its bar
        zeichneLinealStriche(p, step, bottom,
                             [](std::int64_t ticks) { return QString::number(ticks / kTicksPerBar + 1); });
        // --- the end of the pass: there the loop starts from the beginning again
        if (hasClips)
        {
            QColor end = text;
            end.setAlpha(120);
            p.setPen(QPen(end, 1.0));
            p.drawLine(xEnd, 0, xEnd, bottom);
        }
    };
    const auto drawTopLayer = [&] {
        if (!m_playing)
        {
            // B4: where Play starts — a green marker if it is not the beginning
            if (m_startSteps <= 0.0) return;
            const int perBar = std::max(1, m_loop.stepsPerBar());
            const int x = xVon(static_cast<std::int64_t>(m_startSteps / perBar * static_cast<double>(kTicksPerBar)));
            const QColor green(80, 200, 120);
            p.setPen(QPen(green, 1.5));
            p.drawLine(x, 0, x, bottom);
            p.setPen(Qt::NoPen);
            p.setBrush(green);
            const QPoint peak[3] = {QPoint(x - 5, 0), QPoint(x + 5, 0), QPoint(x, 8)};
            p.drawPolygon(peak, 3);
            p.setBrush(Qt::NoBrush);
            return;
        }
        // W8 a (S130): if the composer plays this loop several times, the softer clips paler
        // — like the second marker in the overlap window of the composer
        const int perBar = std::max(1, m_loop.stepsPerBar());
        p.setPen(QPen(QColor(255, 90, 70, 120), 2.0));
        for (const double beside : m_secondarySteps)
        {
            const int xSecondary = xVon(static_cast<std::int64_t>(beside / perBar * static_cast<double>(kTicksPerBar)));
            p.drawLine(xSecondary, 0, xSecondary, bottom);
        }
        const int x = xVon(stelle());
        p.setPen(QPen(QColor(255, 90, 70), 2.0));
        p.drawLine(x, 0, x, bottom);
    };

    // --- first pass: the rows, below the ruler
    p.setClipRect(excerpts.zeilenZeit);
    drawBackdrop();
    p.setFont(font());
    for (int k = 0; k <= channels; ++k)
    {
        const int top = zeileOben(k);
        const int high = zeileHoch(k);
        if (top + high < kLinealHoehe || top > height()) continue;  // scrolled out of the window
        p.setClipRect(excerpts.zeilen);
        p.setPen(line);
        p.drawLine(0, top + high, width(), top + high);
        if (k == channels)
        {
            // the row on which a new channel is created
            p.setPen(pal.color(QPalette::Disabled, QPalette::Text));
            if (namePasst(high))
                p.drawText(QRect(8, top, headerWidth() - 12, high), Qt::AlignLeft | Qt::AlignVCenter,
                           tr("New channel"));
            continue;
        }
        const Channel& channel = m_loop.channels[static_cast<std::size_t>(k)];
        QColor name = text;
        if (!channel.an) name.setAlpha(110);
        p.setPen(name);
        const QString title = channel.an ? channel.name : tr("%1 (off)").arg(channel.name);
        if (namePasst(high))
        {
            // the fader (27e-2, LL12 a): on the right in the header; dim at 0 dB, otherwise framed
            const QRect field = faderField(k);
            const int nameWidth = std::max(0, field.left() - 8 - 6);
            p.drawText(QRect(8, top, nameWidth, high), Qt::AlignLeft | Qt::AlignVCenter,
                       fontMetrics().elidedText(title, Qt::ElideRight, nameWidth));
            const bool active = k == m_faderUnderMouse || k == m_faderDrag;
            QColor textColor = channel.gainDb == 0.0 && !active ? pal.color(QPalette::Disabled, QPalette::Text) : text;
            if (!channel.an) textColor.setAlpha(110);
            if (channel.gainDb != 0.0 || active)
            {
                QColor rim = active ? pal.color(QPalette::Highlight) : line;
                if (!channel.an) rim.setAlpha(110);
                p.setPen(QPen(rim, active ? 1.5 : 1.0));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(QRectF(field).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
            }
            p.setPen(textColor);
            p.drawText(field, Qt::AlignCenter, faderText(channel.gainDb));
        }

        p.setClipRect(excerpts.zeilenZeit);
        for (int c = 0; c < static_cast<int>(channel.clips.size()); ++c)
        {
            const LoopClip& clip = channel.clips[static_cast<std::size_t>(c)];
            const QRect r = clipRectangle(k, c);
            if (r.right() < headerWidth() || r.left() > width()) continue;  // scrolled out of the window
            // Stage 28g (sketch S280): in the overlay the clips are gray and not marked
            const bool overlaid = activeCurve() != nullptr;
            const bool selected = !overlaid && isMarked(k, c);
            QColor color = baseColor(clip.pattern, channel.an);
            if (overlaid)
                color = QColor::fromHsv(std::max(0, color.hue()), std::min(color.saturation(), 25), channel.an ? 115 : 85);
            p.setPen(selected ? QPen(pal.color(QPalette::Highlight), 2.0) : QPen(color.darker(150), 1.0));
            p.setBrush(color);
            // zoomed in, a clip can be many thousands of pixels wide: only what lies
            // in the window is drawn (and a little more, for the rounded corners)
            p.drawRoundedRect(
                r.intersected(QRect(headerWidth() - 12, r.top(), width() - headerWidth() + 24, r.height())), 4, 4);
            p.setBrush(Qt::NoBrush);
            // Stage 15e (SK15-1 a): a wave clip shows its wave, below curve and name
            if (const Pattern* waveform = m_loop.findPattern(clip.pattern); waveform != nullptr && waveform->art == PatternKind::Wave)
                drawWave(p, *waveform, clip, r);
            // Stage 28e (sketch §1a): the expression as a curve on the clip, below the name
            drawExpression(p, k, c, r);

            // the repeats: a dashed line at every pattern boundary
            const Pattern* basis = m_loop.findPattern(clip.pattern);
            if (basis != nullptr && clip.repeats > 1)
            {
                p.setPen(QPen(QColor(255, 255, 255, 150), 1.0, Qt::DashLine));
                for (int times = 1; times < clip.repeats; ++times)
                {
                    const int x = xOfBar(clip.startBar + times * basis->bars);
                    p.drawLine(x, r.top() + 2, x, r.bottom() - 1);
                }
            }

            p.setPen(Qt::white);
            // the name stays at the left border of the window when the
            // start of the clip has scrolled out
            QRect nameField = r.adjusted(6, 0, -4, 0);
            nameField.setLeft(std::max(r.left(), headerWidth()) + 6);
            int free = r.right() - 3;  // up to here there is room for badges on the right
            // the "fx" badge: an effect is switched on at this clip (stage 12);
            // if its switch is off (E1 a), it is shown dim — the chain stays
            if (clip.effects.anyOn() && r.width() >= 48 && namePasst(r.height()))
            {
                const QString marker = QStringLiteral("fx");
                const int labelWidth = fontMetrics().horizontalAdvance(marker) + 8;
                const int markerHeight = std::min(r.height() - 4, fontMetrics().height() + 2);
                const QRect field(r.right() - labelWidth - 3, r.center().y() - markerHeight / 2, labelWidth, markerHeight);
                QColor textColor = Qt::white;
                if (!clip.effectsOn) textColor.setAlpha(90);
                p.setPen(QPen(textColor, 1.0, clip.effectsOn ? Qt::SolidLine : Qt::DotLine));
                p.setBrush(QColor(0, 0, 0, clip.effectsOn ? 70 : 30));
                p.drawRoundedRect(field, 3, 3);
                p.setBrush(Qt::NoBrush);
                p.drawText(field, Qt::AlignCenter, marker);
                nameField.setRight(field.left() - 4);
                free = field.left() - 4;
                p.setPen(Qt::white);  // the name stays bright, even next to a dim badge
            }
            // Stage 15e (SK15-1 a): the badges of a wave clip — ~ Follow tempo, ♪ Autotune
            if (basis != nullptr && basis->art == PatternKind::Wave && r.width() >= 48 && namePasst(r.height()))
            {
                if (const QString marker = waveMarker(*basis, m_loop); !marker.isEmpty())
                {
                    const int labelWidth = fontMetrics().horizontalAdvance(marker) + 8;
                    const int markerHeight = std::min(r.height() - 4, fontMetrics().height() + 2);
                    const QRect field(free - labelWidth, r.center().y() - markerHeight / 2, labelWidth, markerHeight);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 70));
                    p.drawRoundedRect(field, 3, 3);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(Qt::white);
                    p.drawText(field, Qt::AlignCenter, marker);
                    nameField.setRight(std::min(nameField.right(), field.left() - 4));
                    free = field.left() - 4;
                }
            }
            // the Freeze badge (stage 30g, FZ4 a A): to the left of "fx" — solid when frozen,
            // dotted while computing, dashed and dimmer when the clip plays live; if there is no
            // room for the text, only the snowflake (the text is in the tooltip)
            const auto fm = m_freeze.find({k, clip.startBar});
            // the hourglass (stage 30h, FZ5 a A): in the place of the badge, only without a badge; without room
            // for the number only the hourglass
            if (fm != m_freeze.end() && fm->second.state == FrozenState::Off && fm->second.showTime &&
                namePasst(r.height()))
            {
                const int left = std::max(r.left(), headerWidth()) + 6;
                const int nameSpace = std::min(fontMetrics().horizontalAdvance(clip.pattern) + 8, 60);
                QString text = timeText(fm->second);
                if (fontMetrics().horizontalAdvance(text) + 8 > free - left - nameSpace) text = QString(QChar(0x23F3));
                const int labelWidth = fontMetrics().horizontalAdvance(text) + 8;
                if (labelWidth <= free - left)
                {
                    const int markerHeight = std::min(r.height() - 4, fontMetrics().height() + 2);
                    const QRect field(free - labelWidth, r.center().y() - markerHeight / 2, labelWidth, markerHeight);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 70));
                    p.drawRoundedRect(field, 3, 3);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(Qt::white);
                    p.drawText(field, Qt::AlignCenter, text);
                    nameField.setRight(std::min(nameField.right(), field.left() - 4));
                }
            }
            if (fm != m_freeze.end() && fm->second.state != FrozenState::Off && namePasst(r.height()))
            {
                const FreezeMarker& marker = fm->second;
                const int left = std::max(r.left(), headerWidth()) + 6;
                QString text = freezeText(marker);
                // the name keeps room for a piece (at most 60 px), the rest belongs to the badge
                const int nameSpace = std::min(fontMetrics().horizontalAdvance(clip.pattern) + 8, 60);
                const bool brief = fontMetrics().horizontalAdvance(text) + 8 > free - left - nameSpace;
                if (brief)
                    text = marker.isComputing ? QStringLiteral("%1 %").arg(std::lround(100.0 * marker.share))
                                         : QString(QChar(0x2744));
                const bool live = !marker.isComputing && marker.state != FrozenState::Frozen;
                // short and live (changed, missing): the snowflake in a warning triangle (Patrik S144) —
                // in the square it looks as if frozen
                const bool triangle = brief && live;
                const int markerHeight = std::min(r.height() - 4, fontMetrics().height() + 2);
                const int labelWidth = triangle ? markerHeight + markerHeight / 3 : fontMetrics().horizontalAdvance(text) + 8;
                if (labelWidth <= free - left)
                {
                    const QRect field(free - labelWidth, r.center().y() - markerHeight / 2, labelWidth, markerHeight);
                    QColor textColor = Qt::white;
                    if (live && !triangle) textColor.setAlpha(170);
                    p.setPen(QPen(textColor, 1.0,
                                  marker.isComputing ? Qt::DotLine : live && !triangle ? Qt::DashLine : Qt::SolidLine));
                    p.setBrush(QColor(0, 0, 0, live ? 40 : 70));
                    if (triangle)
                    {
                        const QPointF peak(field.center().x() + 0.5, field.top() + 0.5);
                        const QPolygonF form({peak, QPointF(field.right() + 0.5, field.bottom() + 0.5),
                                              QPointF(field.left() + 0.5, field.bottom() + 0.5)});
                        p.drawPolygon(form);
                        p.setBrush(Qt::NoBrush);
                        // the snowflake in the lower, wider part of the triangle, slightly smaller
                        QFont tiny = p.font();
                        if (tiny.pointSizeF() > 0.0)
                            tiny.setPointSizeF(tiny.pointSizeF() * 0.8);
                        else
                            tiny.setPixelSize(std::max(6, tiny.pixelSize() * 4 / 5));
                        p.setFont(tiny);
                        p.drawText(field.adjusted(0, markerHeight / 4, 0, 0), Qt::AlignCenter, text);
                        p.setFont(font());
                    }
                    else
                    {
                        p.drawRoundedRect(field, 3, 3);
                        p.setBrush(Qt::NoBrush);
                        p.drawText(field, Qt::AlignCenter, text);
                    }
                    nameField.setRight(std::min(nameField.right(), field.left() - 4));
                    p.setPen(Qt::white);
                }
            }
            QString label = clip.repeats > 1
                                       ? tr("%1 × %2").arg(clip.pattern).arg(clip.repeats)
                                       : clip.pattern;
            // Stage 28g (finding S280): a clip that is silent over its whole length says so
            if (silentOverWholeLength(clip, m_loop.clipBars(clip))) label = tr("%1 · silent").arg(label);
            if (namePasst(r.height()))
            {
                const QString caption =
                    fontMetrics().elidedText(label, Qt::ElideRight, std::max(0, nameField.width()));
                // Stage 28e: if the curve crosses the name, the name stays readable on a light backing
                if (!clip.expression.empty() && !caption.isEmpty())
                {
                    const QRect reason =
                        p.boundingRect(nameField, Qt::AlignLeft | Qt::AlignVCenter, caption).adjusted(-3, 0, 3, 0);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 70));
                    p.drawRoundedRect(reason, 3, 3);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(Qt::white);
                }
                p.drawText(nameField, Qt::AlignLeft | Qt::AlignVCenter, caption);
            }
        }
    }
    drawTempo(p);  // SPT-5: the tempo row below the ruler
    p.setClipRect(excerpts.zeilen);
    p.setPen(line);
    p.drawLine(headerWidth() - 1, 0, headerWidth() - 1, bottom);
    // --- a channel is dragged by its name (7b a, as in the composer): its row
    //     highlighted, a line at the edge of the row where it lands
    if (m_channelDrag >= 0 && m_channelTarget >= 0 && m_channelDrag < channels)
    {
        QColor bright = pal.color(QPalette::Highlight);
        bright.setAlpha(45);
        p.fillRect(QRect(0, zeileOben(m_channelDrag), width(), zeileHoch(m_channelDrag)), bright);
        if (m_channelTarget != m_channelDrag)
        {
            // dragged down it lands BELOW the target row, dragged up above it
            const int y = zeileOben(m_channelTarget + (m_channelTarget > m_channelDrag ? 1 : 0));
            p.setPen(QPen(pal.color(QPalette::Highlight), 3.0));
            p.drawLine(0, y, width(), y);
        }
    }
    p.setClipRect(excerpts.zeilenZeit);
    if (m_handle == Handle::Frame && m_dragRunning)
    {
        // the frame that marks clips
        QColor area = pal.color(QPalette::Highlight);
        p.setPen(QPen(area, 1.0, Qt::DashLine));
        area.setAlpha(40);
        p.setBrush(area);
        p.drawRect(m_frame);
        p.setBrush(Qt::NoBrush);
    }
    drawTopLayer();

    // --- second pass: the ruler, above everything that has scrolled beneath it
    p.setClipRect(excerpts.lineal);
    p.fillRect(excerpts.lineal, pal.color(QPalette::AlternateBase));
    p.setClipRect(excerpts.linealZeit);
    drawBackdrop();
    p.setClipRect(excerpts.lineal);
    p.setPen(line);
    p.drawLine(headerWidth() - 1, 0, headerWidth() - 1, bottom);
    // Stage 28g (Ü1 a, sketch S280): on the left in the header the buttons of the overlays
    if (overlayButton(0).isValid())
    {
        p.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        p.drawText(QRect(8, 0, headerWidth() - 8, kLinealHoehe), Qt::AlignLeft | Qt::AlignVCenter, tr("Overlay"));
        const auto& curves = clipCurves();
        for (int nr = 0; nr < static_cast<int>(curves.size()); ++nr)
        {
            const QRect button = overlayButton(nr);
            if (!button.isValid()) break;
            const bool an = curves[static_cast<std::size_t>(nr)].id == m_overlay;
            p.setPen(QPen(an ? pal.color(QPalette::Highlight) : line, 1.0));
            p.setBrush(an ? pal.color(QPalette::Highlight) : QBrush(Qt::NoBrush));
            p.drawRoundedRect(QRectF(button).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
            p.setBrush(Qt::NoBrush);
            p.setPen(an ? pal.color(QPalette::HighlightedText) : text);
            p.drawText(button, Qt::AlignCenter, curves[static_cast<std::size_t>(nr)].name);
        }
    }
    p.setClipRect(excerpts.linealZeit);
    drawTopLayer();
}

BarRuler::Handle BarRuler::gripAt(QPoint place, int* channel, int* clip) const
{
    *channel = -1;
    *clip = -1;
    if (!m_loaded || place.x() < headerWidth()) return Handle::None;
    const int k = channelAt(place.y());
    if (k < 0) return Handle::None;
    const auto& clips = m_loop.channels[static_cast<std::size_t>(k)].clips;
    for (int c = 0; c < static_cast<int>(clips.size()); ++c)
    {
        const QRect r = clipRectangle(k, c);
        if (!r.contains(place)) continue;
        *channel = k;
        *clip = c;
        // a narrow clip can only be moved: otherwise one would never hit its center
        if (r.width() >= 4 * kEdgeProximity)
        {
            if (place.x() - r.left() < kEdgeProximity) return Handle::EdgeLeft;
            if (r.right() - place.x() < kEdgeProximity) return Handle::EdgeRight;
        }
        return Handle::Move;
    }
    return Handle::None;
}

void BarRuler::mousePressEvent(QMouseEvent* event)
{
    merkeTaste(true);  // for this long the view does not follow along
    if (m_loaded && event->button() == Qt::MiddleButton && m_handle == Handle::None)
    {
        beginneSchwenken(event->position().toPoint());
        return;
    }
    if (!m_loaded || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    if (place.y() < kLinealHoehe && place.x() < headerWidth())
    {
        // Stage 28g (Ü1 a): an overlay button switches the overlay on or off
        const auto& curves = clipCurves();
        for (int nr = 0; nr < static_cast<int>(curves.size()); ++nr)
            if (overlayButton(nr).contains(place))
            {
                const QString& id = curves[static_cast<std::size_t>(nr)].id;
                setOverlay(id == m_overlay ? QString() : id);
                return;
            }
    }
    if (place.y() < kLinealHoehe)
    {
        // B4 (S124): a click in the ruler selects the position — jump there or start there
        m_inRuler = true;
        Q_EMIT positionSelected(stepAtX(place.x()));
        return;
    }
    // SPT-5 (§4q): in the tempo row a point of the tempo lane
    if (zeileBei(place.y()) == -1)
    {
        if (place.x() >= headerWidth()) pressTempo(place, event->modifiers());
        return;
    }
    // at the fader (27e-2, LL12 a): Ctrl+click sets 0 dB, otherwise the mouse drags it vertically
    if (const int fader = faderAt(place); fader >= 0)
    {
        if ((event->modifiers() & Qt::ControlModifier) != 0)
        {
            setChannelGain(fader, 0.0);
            return;
        }
        m_faderDrag = fader;
        m_faderStartY = place.y();
        m_faderStartDb = m_loop.channels[static_cast<std::size_t>(fader)].gainDb;
        m_beforeDrag = m_loop;
        return;
    }
    // at the channel name (7b a): the channel can be dragged to another slot —
    // it is prepared here and dragged only once the mouse moves
    if (place.x() < headerWidth() && channelAt(place.y()) >= 0)
    {
        m_channelDrag = channelAt(place.y());
        m_channelTarget = -1;
        m_channelDragStart = place;
        return;
    }
    int channel = -1;
    int clip = -1;
    const Handle grip = gripAt(place, &channel, &clip);
    const bool ctrl = (event->modifiers() & Qt::ControlModifier) != 0;
    m_clickCollects = false;
    // Stage 28g (Ü1 a): in the overlay grab a point — or set one anywhere in the clip
    // and keep dragging; clips are neither moved nor marked by this
    if (const ClipCurve* curve = activeCurve())
    {
        if (grip == Handle::None) return;
        int point = expressionPointAt(channel, clip, place);
        const bool fresh = point < 0;
        m_beforeDrag = m_loop;
        if (fresh && onExpression(channel, clip, place))
        {
            LoopClip& c = m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
            const bool free = (event->modifiers() & Qt::AltModifier) != 0;
            point = placeExpressionPoint(
                c, {clipPositionAt(c, place.x(), free), curve->valueFromShare(expressionAt(clipRectangle(channel, clip), place.y()))});
            if (point < 0) m_loop = m_beforeDrag;
        }
        if (point >= 0)
        {
            m_handle = Handle::Expression;
            m_expressionIndex = point;
            m_expressionNew = fresh;
            m_dragChannel = channel;
            m_dragClip = clip;
            m_dragRunning = false;
            update();
        }
        return;
    }
    if (grip == Handle::None)
    {
        // free area: from here a frame can be drawn; with Ctrl
        // what it hits is added to the marks
        if (place.x() >= headerWidth())
        {
            m_handle = Handle::Frame;
            m_dragRunning = false;
            m_dragStart = place;
            m_frame = {};
            m_beforeDrag = m_loop;
            m_groupBefore = ctrl ? m_group : std::vector<ClipPlace>{};
        }
        if (!ctrl) select(-1, -1);
        return;
    }
    if (ctrl)
    {
        toggleMark(channel, clip);  // added or removed; nothing is dragged here
        return;
    }
    // A press on one of several marked clips leaves the marks
    // in place: this way the group can be dragged. An edge always belongs to only
    // one clip.
    if (grip == Handle::Move && m_group.size() > 1 && isMarked(channel, clip))
    {
        m_clickCollects = true;
        m_channel = channel;
        m_clip = clip;
        update();
        Q_EMIT selectionChanged();
    }
    else
        select(channel, clip);
    m_handle = grip;
    m_dragRunning = false;
    m_dragStart = place;
    m_dragChannel = channel;
    m_dragClip = clip;
    m_beforeDrag = m_loop;
    m_groupBefore = m_group;
    m_goodChannel = 0;
    m_goodBar = 0;
    m_dragOffset = stelleVon(place.x()) -
                   m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)].startBar *
                       kTicksPerBar;
}

void BarRuler::dragTo(QPoint place)
{
    if (m_handle == Handle::Frame)
    {
        m_frame = QRect(m_dragStart, place).normalized();
        update();
        return;
    }
    const std::int64_t mouse = stelleVon(place.x());
    if (m_handle == Handle::Move && m_groupBefore.size() > 1)
    {
        // The group as a whole: all by the same bars and channels. If there is no
        // room at the position under the mouse, it stays at the last one where
        // there was room.
        const auto& previous = m_beforeDrag.channels[static_cast<std::size_t>(m_dragChannel)].clips;
        const ClipPlace dragged{m_dragChannel, previous[static_cast<std::size_t>(m_dragClip)].startBar};
        const int channels = static_cast<int>(m_beforeDrag.channels.size());
        const int channelOffset = std::clamp(zeileBei(place.y()), 0, channels - 1) - m_dragChannel;
        const int barOffset = nextBar(mouse - m_dragOffset) - dragged.startBar;
        const auto attempts = [this](int channelOffset, int barOffset) {
            Loop probe = m_beforeDrag;
            std::vector<ClipPlace> places = m_groupBefore;
            if (channelOffset == 0 && barOffset == 0)
            {
                m_loop = m_beforeDrag;
                m_group = m_groupBefore;
                return true;
            }
            if (!shiftClips(probe, places, channelOffset, barOffset)) return false;
            m_loop = std::move(probe);
            m_group = std::move(places);
            return true;
        };
        if (attempts(channelOffset, barOffset))
        {
            m_goodChannel = channelOffset;
            m_goodBar = barOffset;
        }
        else
            (void)attempts(m_goodChannel, m_goodBar);
        // the dragged clip stays the clicked one
        const auto nr = std::find(m_groupBefore.begin(), m_groupBefore.end(), dragged) - m_groupBefore.begin();
        if (nr < static_cast<std::ptrdiff_t>(m_group.size()))
        {
            m_channel = m_group[static_cast<std::size_t>(nr)].channel;
            m_clip = findClip(m_loop, m_group[static_cast<std::size_t>(nr)]);
        }
        update();
        return;
    }
    m_loop = m_beforeDrag;
    int target = m_dragChannel;
    int slot = m_dragClip;
    switch (m_handle)
    {
        case Handle::Move:
        {
            // the row under the mouse: the clip changes its channel
            const int channels = static_cast<int>(m_beforeDrag.channels.size());
            const int requestedChannel = std::clamp(zeileBei(place.y()), 0, channels - 1);
            const int fresh = shiftClip(m_loop, m_dragChannel, m_dragClip, requestedChannel, nextBar(mouse - m_dragOffset));
            if (fresh >= 0)
            {
                target = requestedChannel;
                slot = fresh;
            }
            break;
        }
        case Handle::EdgeLeft:
            slot = setStart(m_loop, m_dragChannel, m_dragClip, nextBar(mouse));
            break;
        case Handle::EdgeRight:
            slot = setEnd(m_loop, m_dragChannel, m_dragClip, nextBar(mouse));
            break;
        case Handle::Frame:
        case Handle::Expression:  // drags `dragExpression`
        case Handle::None:
            return;
    }
    m_channel = target;
    m_clip = slot;
    m_group.clear();
    sanitizeGroup();
    // the length of the timeline stays as it was during the drag: if the
    // scale changed under the mouse, the clip would run away from it. It is measured anew
    // on release.
    update();
}

void BarRuler::abortDrag()
{
    if (m_handle == Handle::None) return;
    if (m_handle == Handle::Frame)
        m_frame = {};
    else if (m_handle == Handle::Expression)
    {
        m_loop = m_beforeDrag;  // Stage 28e: the point goes back (a new one disappears)
        m_expressionIndex = -1;
    }
    else if (m_handle == Handle::Tempo || m_handle == Handle::TempoHandle || m_handle == Handle::TempoLine)
    {
        m_loop = m_beforeDrag;  // SPT-5: the tempo lane as before the press
        m_tempoIndex = -1;
        unsetCursor();
    }
    else if (m_dragRunning)
    {
        m_loop = m_beforeDrag;
        m_channel = m_dragChannel;
        m_clip = m_dragClip;
        m_group = m_groupBefore;
    }
    m_handle = Handle::None;
    m_dragRunning = false;
    m_clickCollects = false;
    update();
}

void BarRuler::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (m_inRuler && (event->buttons() & Qt::LeftButton))
    {
        Q_EMIT positionSelected(stepAtX(place.x()));  // Dragging in the ruler: the position follows
        return;
    }
    if (schwenkt())
    {
        schwenkeZu(place);
        return;
    }
    if (m_faderDrag >= 0 && (event->buttons() & Qt::LeftButton))
    {
        // 0.1 dB per pixel in steps of 0.5 dB; with Shift 0.02 dB per pixel in steps of 0.1 dB
        const bool fine = (event->modifiers() & Qt::ShiftModifier) != 0;
        const double step = fine ? 0.1 : 0.5;
        const double raw = m_faderStartDb + (m_faderStartY - place.y()) * (fine ? 0.02 : 0.1);
        const double db = std::clamp(std::round(raw / step) * step, kChannelGainMinDb, kChannelGainMaxDb);
        m_loop = m_beforeDrag;
        m_loop.channels[static_cast<std::size_t>(m_faderDrag)].gainDb = db;
        setCursor(Qt::SizeVerCursor);
        update();
        Q_EMIT hint(tr("Channel gain: %1").arg(faderText(db)));
        return;
    }
    if (m_channelDrag >= 0 && (event->buttons() & Qt::LeftButton))
    {
        // a channel is dragged by its name: it would drop on the row under the mouse
        if (m_channelTarget < 0 && (place - m_channelDragStart).manhattanLength() < 4) return;
        const int rows = static_cast<int>(m_loop.channels.size());
        m_channelTarget = std::clamp(zeileBei(place.y()), 0, std::max(0, rows - 1));
        setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
    if (m_handle == Handle::Expression && (event->buttons() & Qt::LeftButton))
    {
        dragExpression(place, (event->modifiers() & Qt::AltModifier) != 0);
        return;
    }
    const bool tempoDrag = m_handle == Handle::Tempo || m_handle == Handle::TempoHandle || m_handle == Handle::TempoLine;
    if (tempoDrag && (event->buttons() & Qt::LeftButton))
    {
        if (!m_dragRunning && (place - m_dragStart).manhattanLength() < 3) return;
        dragTempo(place, (event->modifiers() & Qt::AltModifier) != 0);
        return;
    }
    // SPT-5: over the tempo row cursor and hint say what is possible (§4q)
    if (m_loaded && m_handle == Handle::None && zeileBei(place.y()) == -1 && place.x() >= headerWidth())
    {
        setFaderUnderMouse(-1);
        Q_EMIT hint(tempoGesture(place));
        m_hintTempo = true;
        setCursor(tempoPointAt(place) >= 0   ? Qt::OpenHandCursor
                  : tempoLineAt(place) >= 0 ? Qt::SizeHorCursor
                                             : Qt::CrossCursor);
        return;
    }
    if (m_hintTempo)
    {
        m_hintTempo = false;
        Q_EMIT hint(QString());
        unsetCursor();
    }
    if (m_handle != Handle::None && (event->buttons() & Qt::LeftButton))
    {
        if (!m_dragRunning && (place - m_dragStart).manhattanLength() < 4) return;
        m_dragRunning = true;
        dragTo(place);
        return;
    }
    if (!m_loaded) return;
    int channel = -1;
    int clip = -1;
    const Handle grip = gripAt(place, &channel, &clip);
    const int fader = faderAt(place);
    setFaderUnderMouse(fader);
    // Stage 28g (Ü1 a): in the overlay cursor and hint say over every clip what is possible
    if (const ClipCurve* curve = activeCurve(); curve != nullptr && grip != Handle::None)
    {
        const int point = expressionPointAt(channel, clip, place);
        const LoopClip& c = m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
        const QString key = QKeySequence(curve->key).toString();
        Q_EMIT hint(point >= 0
                           ? tr("%1 %2 — drag to move, double-click to delete")
                                 .arg(curve->name, curve->valueText(curve->read(c)[static_cast<std::size_t>(point)].value))
                           : tr("%1: click to set a point and drag it (Alt: off the grid); right-click: Clear; %2 or Esc: back to the clips")
                                 .arg(curve->name, key));
        m_hintExpression = true;
        setCursor(point >= 0 ? Qt::SizeAllCursor : Qt::CrossCursor);
        return;
    }
    if (activeCurve() != nullptr && fader < 0)
    {
        // in the overlay beside the clips: no cursor for dragging edges
        if (m_hintExpression)
        {
            m_hintExpression = false;
            Q_EMIT hint(QString());
        }
        if (place.x() < headerWidth() && channelAt(place.y()) >= 0)
            setCursor(Qt::OpenHandCursor);
        else
            unsetCursor();
        return;
    }
    if (m_hintExpression && fader < 0)
    {
        m_hintExpression = false;
        Q_EMIT hint(QString());
    }
    if (fader >= 0)
        setCursor(Qt::SizeVerCursor);  // at the fader: drag vertically
    else if (place.x() < headerWidth() && channelAt(place.y()) >= 0)
        setCursor(Qt::OpenHandCursor);  // at the channel name: the channel can be moved
    else if (grip == Handle::EdgeLeft || grip == Handle::EdgeRight)
        setCursor(Qt::SizeHorCursor);
    else
        unsetCursor();
}

void BarRuler::mouseReleaseEvent(QMouseEvent* event)
{
    merkeTaste(event->buttons() != Qt::NoButton);
    if (m_faderDrag >= 0 && event->button() == Qt::LeftButton)
    {
        // a drag on the fader is one undo step, however far it went
        const Loop dragged = m_loop;
        m_loop = m_beforeDrag;
        m_faderDrag = -1;
        unsetCursor();
        Q_EMIT hint(faderAt(event->position().toPoint()) >= 0 ? faderHint() : QString());
        if (dragged != m_beforeDrag)
            apply(dragged, m_channel, m_clip, tr("Channel gain"));
        else
            update();
        return;
    }
    if (m_inRuler && event->button() == Qt::LeftButton)
    {
        m_inRuler = false;
        return;
    }
    if (schwenkt())
    {
        if (event->button() != Qt::MiddleButton) return;  // another button: the panning goes on
        beendeSchwenken();
        return;
    }
    if (m_channelDrag >= 0 && event->button() == Qt::LeftButton)
    {
        // the channel drops into its new slot — without movement it was only a click
        const int from = m_channelDrag;
        const int to = m_channelTarget;
        m_channelDrag = -1;
        m_channelTarget = -1;
        unsetCursor();
        update();
        if (to >= 0 && to != from) shiftChannel(from, to);
        return;
    }
    if (m_handle == Handle::Expression && event->button() == Qt::LeftButton)
    {
        // Stage 28e: a point set or dragged — one undo step
        const Loop dragged = m_loop;
        m_loop = m_beforeDrag;
        m_handle = Handle::None;
        m_expressionIndex = -1;
        if (dragged != m_beforeDrag)
        {
            const QString name = curveToEdit().name.toLower();
            apply(dragged, m_dragChannel, m_dragClip, m_expressionNew ? tr("Add %1 point").arg(name) : tr("Move %1 point").arg(name));
        }
        else
            update();
        return;
    }
    if ((m_handle == Handle::Tempo || m_handle == Handle::TempoHandle || m_handle == Handle::TempoLine) &&
        event->button() == Qt::LeftButton)
    {
        // SPT-5: a jump set, dragged or new — one undo step
        const Loop dragged = m_loop;
        const Handle grip = m_handle;
        m_loop = m_beforeDrag;
        m_handle = Handle::None;
        m_tempoIndex = -1;
        m_dragRunning = false;
        unsetCursor();
        const QString was = m_tempoJumpNew           ? tr("Add tempo jump")
                            : m_tempoNew               ? tr("Add tempo point")
                            : grip == Handle::TempoLine ? tr("Move tempo jump")
                                                       : tr("Move tempo point");
        if (!reportTempo(dragged, was)) update();
        Q_EMIT hint(tempoGesture(event->position().toPoint()));
        return;
    }
    if (m_handle == Handle::None) return;
    const Handle grip = m_handle;
    const bool dragged = m_dragRunning;
    const bool collects = m_clickCollects;
    m_handle = Handle::None;
    m_dragRunning = false;
    m_clickCollects = false;
    if (grip == Handle::Frame)
    {
        if (dragged)
        {
            // what the frame touches — with Ctrl added to what was already marked
            std::vector<ClipPlace> places = m_groupBefore;
            for (const ClipPlace& place : clipsIm(m_frame)) places.push_back(place);
            m_frame = {};
            mark(places);
        }
        update();
        return;
    }
    if (!dragged)
    {
        // a click without a drag on one of several marked ones: only that one stays
        if (collects) select(m_channel, m_clip);
        return;
    }
    setzeLaenge(displayBars(m_loop) * kTicksPerBar);
    passeRollenAn();
    update();
    if (m_loop == m_beforeDrag) return;
    Q_EMIT selectionChanged();  // the clip has new bars
    Q_EMIT edited(m_loop, grip != Handle::Move ? tr("Resize clip")
                              : m_group.size() > 1       ? tr("Move clips")
                                                          : tr("Move clip"));
}

void BarRuler::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && m_channelDrag >= 0)
    {
        // a channel dragged: Esc leaves it where it was
        m_channelDrag = -1;
        m_channelTarget = -1;
        unsetCursor();
        update();
        return;
    }
    if (event->key() == Qt::Key_Escape && m_handle != Handle::None)
    {
        abortDrag();
        return;
    }
    // Stage 28g (Ü2 a): one key without a modifier per overlay — on, switch, off; Esc off
    if (m_handle == Handle::None && m_loaded && event->modifiers() == Qt::NoModifier)
    {
        for (const ClipCurve& curve : clipCurves())
            if (event->key() == curve.key)
            {
                setOverlay(curve.id == m_overlay ? QString() : curve.id);
                return;
            }
        if (event->key() == Qt::Key_Escape && !m_overlay.isEmpty())
        {
            setOverlay(QString());
            return;
        }
    }
    // in the overlay nothing is marked: Ctrl+A, Del and Ctrl+D then do not apply
    if (!m_overlay.isEmpty())
    {
        QWidget::keyPressEvent(event);
        return;
    }
    if (m_handle == Handle::None && m_loaded && event->key() == Qt::Key_A &&
        event->modifiers() == Qt::ControlModifier)
    {
        markAll();
        return;
    }
    if (m_handle == Handle::None && selection() != nullptr)
    {
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
        {
            (void)deleteSelection();
            return;
        }
        if (event->key() == Qt::Key_D && event->modifiers() == Qt::ControlModifier)
        {
            (void)duplicateSelection();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

void BarRuler::apply(const Loop& fresh, int channel, int clip, const QString& was)
{
    m_loop = fresh;
    setzeLaenge(displayBars(fresh) * kTicksPerBar);
    m_channel = channel;
    m_clip = clip;
    sanitizeGroup();
    updateGeometry();
    passeRollenAn();
    update();
    Q_EMIT selectionChanged();
    Q_EMIT edited(fresh, was);
}

bool BarRuler::newClip(int channel, int bar, PatternKind art)
{
    if (!m_loaded || m_handle != Handle::None) return false;
    Loop fresh = m_loop;
    const int slot = lumi::loop::newClip(fresh, channel, bar, art);
    if (slot < 0) return false;
    m_group.clear();  // afterwards the new clip is marked
    apply(fresh, channel, slot, tr("New clip"));
    return true;
}

bool BarRuler::duplicateSelection()
{
    if (selection() == nullptr || m_handle != Handle::None) return false;
    Loop fresh = m_loop;
    if (m_group.size() > 1)
    {
        // the group as a whole; afterwards the copies are marked
        std::vector<ClipPlace> places = m_group;
        if (!duplicateClips(fresh, places)) return false;
        m_group = places;
        apply(fresh, places.front().channel, findClip(fresh, places.front()), tr("Duplicate clips"));
        return true;
    }
    const int slot = duplicate(fresh, m_channel, m_clip);
    if (slot < 0) return false;
    m_group.clear();
    apply(fresh, m_channel, slot, tr("Duplicate clip"));
    return true;
}

bool BarRuler::deleteSelection()
{
    if (selection() == nullptr || m_handle != Handle::None) return false;
    Loop fresh = m_loop;
    if (m_group.size() > 1)
    {
        if (!deleteClips(fresh, m_group)) return false;
        m_group.clear();
        apply(fresh, -1, -1, tr("Delete clips"));
        return true;
    }
    if (!deleteClip(fresh, m_channel, m_clip)) return false;
    m_group.clear();
    apply(fresh, -1, -1, tr("Delete clip"));
    return true;
}

bool BarRuler::renameBase(const QString& name)
{
    const LoopClip* clip = selection();
    if (clip == nullptr || m_handle != Handle::None) return false;
    Loop fresh = m_loop;
    if (!lumi::loop::renameBase(fresh, clip->pattern, name)) return false;
    apply(fresh, m_channel, m_clip, tr("Rename base"));
    return true;
}

bool BarRuler::editBase()
{
    const LoopClip* clip = selection();
    if (clip == nullptr || m_handle != Handle::None) return false;
    Q_EMIT editorRequested(clip->pattern);
    return true;
}

bool BarRuler::newBaseAndEdit()
{
    const LoopClip* clip = selection();
    if (clip == nullptr || m_handle != Handle::None) return false;
    // if only this clip plays the base, there is nothing to detach: it is already its own
    if (baseUsers(m_loop, clip->pattern) <= 1) return editBase();
    Loop fresh = m_loop;
    const QString name = newBaseFrom(fresh, m_channel, m_clip);
    if (name.isEmpty()) return false;
    apply(fresh, m_channel, m_clip, tr("Make new base"));
    Q_EMIT editorRequested(name);
    return true;
}

bool BarRuler::requestEffects()
{
    if (m_group.empty() || m_handle != Handle::None) return false;
    Q_EMIT effectsRequested();
    return true;
}

bool BarRuler::requestExport()
{
    const LoopClip* clip = selection();
    if (clip == nullptr || m_group.size() > 1 || m_handle != Handle::None) return false;
    Q_EMIT exportRequested(m_channel, clip->startBar);
    return true;
}

bool BarRuler::requestFreeze(bool shouldFreeze)
{
    if (m_group.empty() || m_handle != Handle::None) return false;
    Q_EMIT freezeRequested(shouldFreeze);
    return true;
}

void BarRuler::setFreezeMarkers(std::map<std::pair<int, int>, FreezeMarker> markers)
{
    if (markers == m_freeze) return;
    m_freeze = std::move(markers);
    update();
}

FreezeMarker BarRuler::freezeMarker(int channel, int startBar) const
{
    const auto place = m_freeze.find({channel, startBar});
    return place == m_freeze.end() ? FreezeMarker{} : place->second;
}

QString BarRuler::freezeText(const FreezeMarker& marker)
{
    if (marker.isComputing) return tr("computing… %1 %").arg(std::lround(100.0 * marker.share));
    const QString snowflake(QChar(0x2744));
    switch (marker.state)
    {
    case FrozenState::Off: return {};
    case FrozenState::Frozen: return tr("%1 frozen").arg(snowflake);
    case FrozenState::Changed: return tr("%1 frozen · changed").arg(snowflake);
    case FrozenState::Missing: return tr("%1 frozen · missing").arg(snowflake);
    }
    return {};
}

QString BarRuler::timeText(const FreezeMarker& marker)
{
    if (!marker.showTime || marker.state != FrozenState::Off) return {};
    // FZ9 a: "~" as long as not every sound has been measured yet
    return tr("%1 %2%3 s").arg(QChar(0x23F3)).arg(marker.estimated ? QStringLiteral("~") : QString()).arg(marker.shownS(), 0, 'f', 1);
}

QString BarRuler::freezeTooltip(const FreezeMarker& marker)
{
    if (marker.state == FrozenState::Off && marker.showTime && !marker.isComputing)
        return (marker.estimated ? tr("Computing this clip takes about %1 s of work (about %2 s waiting on %3 threads; "
                                      "estimated until all its sounds are measured) — Freeze clip to start it at once")
                                 : tr("Computing this clip takes %1 s of work (about %2 s waiting on %3 threads) — "
                                      "Freeze clip to start it at once"))
            .arg(marker.workMs / 1000.0, 0, 'f', 1)
            .arg(marker.workMs / 1000.0 / std::max(1, marker.threads), 0, 'f', 1)
            .arg(std::max(1, marker.threads));
    if (marker.isComputing)
        return tr("Freezing this clip — it plays live until the waveform is ready");
    switch (marker.state)
    {
    case FrozenState::Off: return {};
    case FrozenState::Frozen: return tr("Frozen: this clip plays its computed waveform");
    case FrozenState::Changed:
        return tr("Frozen · changed: edited since it was frozen — it plays live and is frozen again when you save");
    case FrozenState::Missing: return tr("Frozen · missing: the waveform is computed again");
    }
    return {};
}

bool BarRuler::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip)
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        // Stage 28g (Ü2 a): the button of an overlay names its key
        const auto& curves = clipCurves();
        for (int nr = 0; nr < static_cast<int>(curves.size()); ++nr)
            if (overlayButton(nr).contains(help->pos()))
            {
                const ClipCurve& curve = curves[static_cast<std::size_t>(nr)];
                QToolTip::showText(help->globalPos(),
                                   tr("%1 overlay (%2): edit the %3 curve of every clip — %2 or Esc: back to the clips")
                                       .arg(curve.name, QKeySequence(curve.key).toString(), curve.name.toLower()),
                                   this);
                return true;
            }
        for (const ClipPlace& place : clipsIm(QRect(help->pos(), QSize(1, 1))))
        {
            const QString text = freezeTooltip(freezeMarker(place.channel, place.startBar));
            if (text.isEmpty()) continue;
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
        QToolTip::hideText();
        event->ignore();
        return true;
    }
    return Achse::event(event);
}

void BarRuler::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!m_loaded || event->button() != Qt::LeftButton) return;
    // SPT-5 (§4q): a double click on a point of the tempo lane — the field for its tempo
    if (const int point = tempoPointAt(event->position().toPoint()); point >= 0)
    {
        askTempoValue(point);
        return;
    }
    if (const int fader = faderAt(event->position().toPoint()); fader >= 0)
    {
        // at the fader (27e-2): type the value — "-6.5", "-6,5", "+3", "-inf"
        m_faderDrag = -1;
        bool ok = false;
        const double now = m_loop.channels[static_cast<std::size_t>(fader)].gainDb;
        const QString defaultValue = now <= kChannelGainMinDb ? QStringLiteral("-inf") : QString::number(now, 'f', 1);
        const QString input =
            lumi::ui::frageText(this, tr("Channel gain"),
                                tr("Gain of %1 in dB, %2 to +%3 (%2 = silent):")
                                    .arg(m_loop.channels[static_cast<std::size_t>(fader)].name)
                                    .arg(kChannelGainMinDb, 0, 'f', 0)
                                    .arg(kChannelGainMaxDb, 0, 'f', 0),
                                defaultValue, &ok)
                .trimmed();
        if (!ok) return;
        QString number = input;
        number.replace(QLatin1Char(','), QLatin1Char('.')).replace(QChar(0x2212), QLatin1Char('-'));
        number.remove(QStringLiteral("dB"), Qt::CaseInsensitive);
        number = number.trimmed();
        if (number.compare(QStringLiteral("-inf"), Qt::CaseInsensitive) == 0 || number == QStringLiteral("-∞"))
        {
            setChannelGain(fader, kChannelGainMinDb);
            return;
        }
        bool numberOk = false;
        const double db = number.toDouble(&numberOk);
        if (numberOk) setChannelGain(fader, db);
        return;
    }
    int channel = -1;
    int clip = -1;
    if (gripAt(event->position().toPoint(), &channel, &clip) == Handle::None) return;
    // Stage 28g (Ü1 a): in the overlay the double click removes a point — and never opens
    // the editor
    if (activeCurve() != nullptr)
    {
        abortDrag();
        if (const int point = expressionPointAt(channel, clip, event->position().toPoint()); point >= 0)
            (void)deleteExpressionPoint(channel, clip, point);
        return;
    }
    abortDrag();  // the second press has prepared a drag
    select(channel, clip);
    (void)editBase();
}

void BarRuler::addChannel()
{
    if (!m_loaded || m_handle != Handle::None) return;
    Loop fresh = m_loop;
    (void)lumi::loop::addChannel(fresh);
    apply(fresh, m_channel, m_clip, tr("Add channel"));
}

void BarRuler::removeChannel(int channel)
{
    if (!m_loaded || m_handle != Handle::None) return;
    Loop fresh = m_loop;
    if (!lumi::loop::removeChannel(fresh, channel)) return;
    // the marks follow their channels; what was in the deleted one is dropped
    m_group.erase(std::remove_if(m_group.begin(), m_group.end(),
                                  [channel](const ClipPlace& place) { return place.channel == channel; }),
                   m_group.end());
    for (ClipPlace& place : m_group)
        if (place.channel > channel) --place.channel;
    // the selection follows its channel; if it was in the deleted one, it is dropped
    const int selected = m_channel == channel ? -1 : m_channel > channel ? m_channel - 1 : m_channel;
    apply(fresh, selected, selected < 0 ? -1 : m_clip, tr("Delete channel"));
}

void BarRuler::renameChannel(int channel, const QString& name)
{
    if (!m_loaded || m_handle != Handle::None) return;
    Loop fresh = m_loop;
    if (!lumi::loop::renameChannel(fresh, channel, name) || fresh == m_loop) return;
    apply(fresh, m_channel, m_clip, tr("Rename channel"));
}

void BarRuler::shiftChannel(int from, int to)
{
    if (!m_loaded || m_handle != Handle::None) return;
    Loop fresh = m_loop;
    if (!lumi::loop::shiftChannel(fresh, from, to)) return;
    // marks and selection stay with their channel
    for (ClipPlace& place : m_group) place.channel = slotAfterMove(place.channel, from, to);
    apply(fresh, m_channel >= 0 ? slotAfterMove(m_channel, from, to) : m_channel, m_clip, tr("Move channel"));
}

void BarRuler::setChannelGain(int channel, double db)
{
    if (!m_loaded || m_handle != Handle::None || channel < 0 || channel >= static_cast<int>(m_loop.channels.size())) return;
    Loop fresh = m_loop;
    fresh.channels[static_cast<std::size_t>(channel)].gainDb = std::clamp(db, kChannelGainMinDb, kChannelGainMaxDb);
    if (fresh == m_loop) return;
    apply(fresh, m_channel, m_clip, tr("Channel gain"));
}

QRect BarRuler::faderField(int channel) const
{
    if (channel < 0 || channel >= static_cast<int>(m_loop.channels.size())) return {};
    const int high = zeileHoch(channel);
    if (!namePasst(high)) return {};
    const QFontMetrics mass = fontMetrics();
    const int labelWidth = mass.horizontalAdvance(QStringLiteral("−60.0 dB")) + 10;
    const int fieldHeight = mass.height() + 4;
    return {headerWidth() - labelWidth - 8, zeileOben(channel) + (high - fieldHeight) / 2, labelWidth, fieldHeight};
}

int BarRuler::faderAt(QPoint place) const
{
    if (!m_loaded || place.x() >= headerWidth() || place.y() < kLinealHoehe) return -1;
    const int channel = channelAt(place.y());
    return channel >= 0 && faderField(channel).contains(place) ? channel : -1;
}

QString BarRuler::faderText(double db)
{
    if (db <= kChannelGainMinDb) return QStringLiteral("−∞ dB");
    const double rounded = std::round(db * 10.0) / 10.0;
    if (rounded == 0.0) return QStringLiteral("0.0 dB");
    return (rounded > 0.0 ? QStringLiteral("+") : QStringLiteral("−")) + QString::number(std::abs(rounded), 'f', 1) +
           QStringLiteral(" dB");
}

QString BarRuler::faderHint()
{
    return tr("Channel gain · drag up or down or turn the wheel, with Shift in fine steps · double-click to type · "
              "Ctrl+click for 0 dB");
}

void BarRuler::setFaderUnderMouse(int channel)
{
    if (channel == m_faderUnderMouse) return;
    m_faderUnderMouse = channel;
    update();
    Q_EMIT hint(channel >= 0 ? faderHint() : QString());
}

void BarRuler::leaveEvent(QEvent* event)
{
    if (m_faderDrag < 0) setFaderUnderMouse(-1);
    lumi::ui::Achse::leaveEvent(event);
}

void BarRuler::wheelEvent(QWheelEvent* event)
{
    // over the fader (27e-2): the wheel sets it — 0.5 dB per notch, with Shift 0.1 dB
    const Qt::KeyboardModifiers keys =
        event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    const int fader = faderAt(event->position().toPoint());
    if (fader < 0 || (keys != Qt::NoModifier && keys != Qt::ShiftModifier))
    {
        lumi::ui::Achse::wheelEvent(event);
        return;
    }
    const QPoint degrees = event->angleDelta();
    m_faderRadRest += degrees.y() != 0 ? degrees.y() : degrees.x();  // with Shift the system often reports the wheel as
                                                                     // horizontal
    const int notches = m_faderRadRest / 120;
    m_faderRadRest -= notches * 120;
    if (notches != 0)
    {
        const double step = keys == Qt::ShiftModifier ? 0.1 : 0.5;
        const double now = m_loop.channels[static_cast<std::size_t>(fader)].gainDb;
        setChannelGain(fader, std::round((now + notches * step) / step) * step);
    }
    event->accept();
}

void BarRuler::setChannelOn(int channel, bool an)
{
    if (!m_loaded || m_handle != Handle::None) return;
    Loop fresh = m_loop;
    if (!lumi::loop::setChannelOn(fresh, channel, an) || fresh == m_loop) return;
    apply(fresh, m_channel, m_clip, an ? tr("Channel on") : tr("Channel off"));
}

// --- Stage 33: patterns, clips and tracks as files ---------------------------------

namespace
{

BarRuler::FileChoice& fileChoiceInTest()
{
    static BarRuler::FileChoice choice;
    return choice;
}

QString filterOf(ExchangeKind art)
{
    switch (art)
    {
    case ExchangeKind::Pattern: return BarRuler::tr("Pattern (*.lvpattern);;All files (*)");
    case ExchangeKind::Clip: return BarRuler::tr("Clip (*.lvclip);;All files (*)");
    case ExchangeKind::Lane: return BarRuler::tr("Track (*.lvtrack);;All files (*)");
    }
    return {};
}

QString wordOf(ExchangeKind art)
{
    switch (art)
    {
    case ExchangeKind::Pattern: return BarRuler::tr("pattern");
    case ExchangeKind::Clip: return BarRuler::tr("clip");
    case ExchangeKind::Lane: return BarRuler::tr("track");
    }
    return {};
}

/// A message via the dialog path of the UI helper (can be queried in tests).
void notify(QWidget* parent, QMessageBox::Icon art, const QString& title, const QString& text)
{
    QMessageBox box(art, title, text, QMessageBox::Ok, parent);
    lumi::ui::fuehreDialogAus(box);
}

/// Asks for the file — suggested in the user folder of the kind under `name`.
QString askForFile(QWidget* parent, bool saving, ExchangeKind art, const QString& title, const QString& name)
{
    const QString folder = ownExchangeFolder(art);
    if (!folder.isEmpty()) (void)QDir().mkpath(folder);
    const QString file = name.isEmpty() ? QString() : ownName(name) + exchangeExtension(art);
    const QString suggestion = file.isEmpty() ? folder : QDir(folder).filePath(file);
    return BarRuler::askForFilePath(parent, saving, title, suggestion, filterOf(art));
}

bool write(QWidget* parent, ExchangeKind art, const std::optional<Loop>& part, const QString& title, const QString& name)
{
    if (!part) return false;
    QString filePath = askForFile(parent, true, art, title, name);
    if (filePath.isEmpty()) return false;
    if (QFileInfo(filePath).suffix().isEmpty()) filePath += exchangeExtension(art);
    if (saveExchange(art, *part, filePath)) return true;
    notify(parent, QMessageBox::Warning, title, BarRuler::tr("Could not write %1").arg(QDir::toNativeSeparators(filePath)));
    return false;
}

}  // namespace

void BarRuler::setFileChoiceForTests(FileChoice choice)
{
    fileChoiceInTest() = std::move(choice);
}

QString BarRuler::askForFilePath(QWidget* parent, bool saving, const QString& title, const QString& suggestion, const QString& filter)
{
    if (fileChoiceInTest()) return fileChoiceInTest()(saving, title, suggestion, filter);
    return saving ? QFileDialog::getSaveFileName(parent, title, suggestion, filter)
                     : QFileDialog::getOpenFileName(parent, title, suggestion, filter);
}

// --- Stage 15e: wave clips -------------------------------------------------------------

bool BarRuler::newWaveClip(int channel, int bar)
{
    if (!m_loaded || m_handle != Handle::None) return false;
    QSettings settings;
    const QString folder = settings.value(QLatin1String(kWaveFolder)).toString();
    const QString title = tr("New wave clip");
    const QString filter = tr("Audio (*.wav *.mp3 *.flac *.ogg);;All files (*)");
    const QString filePath = askForFilePath(this, false, title, folder, filter);
    if (filePath.isEmpty()) return false;
    settings.setValue(QLatin1String(kWaveFolder), QFileInfo(filePath).absolutePath());
    // WV2 a: the same prompt as for a sample layer (S2 a), with the same flag
    const SampleCopy choice =
        selectSampleCopy(this, filePath, tr("Without a copy the pattern names the file at"), QStringLiteral("loopWaveCopyDialog"));
    if (choice == SampleCopy::Ask) return false;
    const QString soundRef = choice == SampleCopy::Copy ? addToOwn(filePath) : filePath;
    if (soundRef.isEmpty())
    {
        notify(this, QMessageBox::Warning, title, tr("Could not copy %1 to My samples").arg(QDir::toNativeSeparators(filePath)));
        return false;
    }
    return insertWaveClip(channel, bar, soundRef);
}

bool BarRuler::insertWaveClip(int channel, int bar, const QString& soundRef)
{
    if (!m_loaded || m_handle != Handle::None) return false;
    const double seconds = waveImage(soundRef).seconds;
    Loop fresh = m_loop;
    const std::optional<ClipPlace> place =
        lumi::loop::newWaveClip(fresh, channel, bar, soundRef, QFileInfo(soundFile(soundRef)).completeBaseName(), seconds);
    if (!place) return false;
    m_group.clear();  // afterwards the new clip is marked
    apply(fresh, place->channel, findClip(fresh, *place), tr("New wave clip"));
    return true;
}

void BarRuler::setDecoder(Decoder decoder)
{
    m_decoder = std::move(decoder);
    m_images.clear();
    update();
}

const WaveImage& BarRuler::waveImage(const QString& soundRef) const
{
    const QString file = soundFile(soundRef);
    const QFileInfo info(file);
    const QString status = file + QLatin1Char('|') + QString::number(info.size()) + QLatin1Char('|') +
                          QString::number(info.lastModified().toMSecsSinceEpoch());
    if (const auto place = m_images.find(status); place != m_images.end()) return place->second;
    return m_images.emplace(status, waveImageOf(file, m_decoder)).first->second;
}

QString BarRuler::waveMarker(const Pattern& basis)
{
    QString marker;
    if (basis.wave.followsTempo) marker += QLatin1Char('~');
    if (!basis.wave.autotune.sections.empty()) marker += QChar(0x266A);
    return marker;
}

QString BarRuler::waveMarker(const Pattern& basis, const Loop& loop)
{
    // Stage 15k-2 (WV7 a): after Bounce, if the pattern it originates from is no longer the same
    QString marker = waveMarker(basis);
    if (sourceChanged(loop, basis)) marker += (marker.isEmpty() ? QString() : QStringLiteral(" ")) + tr("source changed");
    return marker;
}

void BarRuler::drawWave(QPainter& p, const Pattern& basis, const LoopClip& clip, const QRect& r)
{
    if (basis.wave.file.isEmpty() || m_loop.bpm <= 0.0 || m_loop.stepsPerBeat <= 0) return;
    const WaveImage& image = waveImage(basis.wave.file);
    if (image.peaks.empty()) return;
    const int all = basis.bars * std::max(1, clip.repeats);
    const double pxPerBar = all > 0 ? static_cast<double>(xOfBar(clip.startBar + all) - xOfBar(clip.startBar)) / all : 0.0;
    if (pxPerBar <= 0.0) return;
    const double stepsPerBar = m_loop.stepsPerBar();
    const double patternSteps = basis.bars * stepsPerBar;
    const double stepS = 60.0 / m_loop.bpm / m_loop.stepsPerBeat;
    const WaveSpec& w = basis.wave;
    const double end = w.end > 0.0 ? std::min(w.end, image.seconds) : image.seconds;
    const double tempo = waveTempoFactor(w, m_loop.bpm);  // Stage 15j: stretched with Follow tempo
    const double center = r.center().y();
    const double half = r.height() * 0.4;
    p.setPen(QColor(255, 255, 255, 110));
    const int left = std::max(r.left() + 1, headerWidth());
    const int right = std::min(r.right() - 1, width());
    // SPT-3 (SPT3-1 a): under a tempo lane the file follows the steps to the reference tempo with
    // *Follow tempo*; without it the file runs in time from the start of its repeat
    const bool withLane = !m_loop.tempo.empty();
    const TempoMap axis = m_loop.timeline();
    const double clipStep = static_cast<double>(clip.startBar) * stepsPerBar;
    const auto secondAt = [&](double imClip) {
        const double round = std::floor(imClip / patternSteps) * patternSteps;
        const double s = imClip - round;
        if (w.followsTempo && w.referenceBpm > 0.0) return w.start + (s - w.offset) * 60.0 / (w.referenceBpm * m_loop.stepsPerBeat);
        const double start = clipStep + round;
        return w.start + (axis.msAt(start + s) - axis.msAt(start + w.offset)) / 1000.0;
    };
    for (int x = left; x < right; ++x)
    {
        // the position in the pattern (every repeat starts anew) and the seconds of the file there
        const double s0 = std::fmod((x - r.left()) / pxPerBar * stepsPerBar, patternSteps);
        const double s1 = s0 + stepsPerBar / pxPerBar;
        const double imClip = (x - r.left()) / pxPerBar * stepsPerBar;
        const double f0 = withLane ? std::max(w.start, secondAt(imClip))
                                  : std::max(w.start, w.start + (s0 - w.offset) * stepS * tempo);
        const double f1 = withLane ? std::min(end, secondAt(imClip + stepsPerBar / pxPerBar))
                                  : std::min(end, w.start + (s1 - w.offset) * stepS * tempo);
        if (f1 <= f0) continue;
        const float peak = wavePeak(image, f0, f1);
        p.drawLine(QPointF(x + 0.5, center - peak * half), QPointF(x + 0.5, center + peak * half));
    }
}

bool BarRuler::exportPatternToFile(int channel, int clip)
{
    if (!m_loaded || channel < 0 || channel >= static_cast<int>(m_loop.channels.size())) return false;
    const Channel& k = m_loop.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return false;
    const QString pattern = k.clips[static_cast<std::size_t>(clip)].pattern;
    return write(this, ExchangeKind::Pattern, patternFile(m_loop, pattern), tr("Export pattern"), pattern);
}

bool BarRuler::exportClipToFile(int channel, int clip)
{
    const std::optional<Loop> part = m_loaded ? clipFile(m_loop, channel, clip) : std::nullopt;
    return write(this, ExchangeKind::Clip, part, tr("Export clip"),
                    part ? part->channels[0].clips[0].pattern : QString());
}

bool BarRuler::exportChannelToFile(int channel)
{
    const std::optional<Loop> part = m_loaded ? trackFile(m_loop, channel) : std::nullopt;
    return write(this, ExchangeKind::Lane, part, tr("Export track"), part ? part->channels[0].name : QString());
}

bool BarRuler::importData(ExchangeKind art, int channel, int bar)
{
    if (!m_loaded || m_handle != Handle::None) return false;
    const QString title = art == ExchangeKind::Pattern ? tr("Import pattern")
                          : art == ExchangeKind::Clip ? tr("Import clip")
                                                      : tr("Import track");
    const QString filePath = askForFile(this, false, art, title, QString());
    if (filePath.isEmpty()) return false;
    Loop part;
    QStringList missing;
    bool tooNew = false;
    if (!loadExchange(filePath, art, part, &missing, &tooNew))
    {
        notify(this, QMessageBox::Warning, title,
              tooNew ? tr("%1 was written by a newer version of LumiViz.").arg(QFileInfo(filePath).fileName())
                    : tr("%1 is not a %2 file.").arg(QFileInfo(filePath).fileName(), wordOf(art)));
        return false;
    }
    Loop fresh = m_loop;
    const Insertion e = insertInto(fresh, std::move(part), art, channel, bar);
    if (e.channel < 0) return false;
    // afterwards the inserted clip is marked (none for a track)
    int clip = -1;
    if (art != ExchangeKind::Lane)
        clip = findClip(fresh, ClipPlace{e.channel, std::max(0, bar)});
    m_group.clear();
    apply(fresh, e.channel, clip, title);

    QStringList text;
    if (e.converted)
    {
        text << tr("Converted to this loop: %1 beats per bar, %2 steps per beat.")
                    .arg(fresh.beatsPerBar)
                    .arg(fresh.stepsPerBeat);
        if (e.conversion.shifted > 0)
            text << tr("Drum hits moved to the nearest step: %1, of which merged: %2.")
                        .arg(e.conversion.shifted)
                        .arg(e.conversion.merged);
    }
    for (const QString& name : e.renamed) text << tr("A different pattern of that name exists — imported as %1.").arg(name);
    if (e.newChannel && art != ExchangeKind::Lane) text << tr("No room at that bar — placed in a new channel.");
    if (e.withoutControlSignal > 0)
        text << tr("A sidechain named a channel that is not in the file — it has no channel now (%1).")
                    .arg(e.withoutControlSignal);
    text += missing;
    if (!text.isEmpty()) notify(this, QMessageBox::Information, title, text.join(QLatin1Char('\n')));
    return true;
}

bool BarRuler::overlayMenu(const QContextMenuEvent& event)
{
    const ClipCurve* curve = activeCurve();
    if (curve == nullptr) return false;
    int channel = -1;
    int clip = -1;
    if (gripAt(event.pos(), &channel, &clip) == Handle::None) return false;
    QMenu menu(this);
    const int point = expressionPointAt(channel, clip, event.pos());
    QAction* deleteAction = menu.addAction(tr("Delete point"), this, [this, channel, clip, point] {
        (void)deleteExpressionPoint(channel, clip, point);
    });
    deleteAction->setObjectName(QStringLiteral("loopOverlayDeletePoint"));
    deleteAction->setEnabled(point >= 0);
    const bool hasCurve =
        !curve->read(m_loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)]).empty();
    QAction* clearAction = menu.addAction(tr("Clear %1").arg(curve->name.toLower()), this,
                                     [this, channel, clip] { (void)clearExpression(channel, clip); });
    clearAction->setObjectName(QStringLiteral("loopOverlayClear"));
    clearAction->setEnabled(hasCurve);
    menu.addSeparator();
    menu.addAction(tr("Back to the clips (%1)").arg(QKeySequence(curve->key).toString()), this,
                   [this] { setOverlay(QString()); })
        ->setObjectName(QStringLiteral("loopOverlayLeave"));
    lumi::ui::zeigeMenue(menu, event.globalPos());
    return true;
}

void BarRuler::contextMenuEvent(QContextMenuEvent* event)
{
    if (!m_loaded) return;
    const QPoint place = event->pos();
    QMenu menu(this);
    if (place.y() < kLinealHoehe)
    {
        fuelleZoomMenue(menu);
        lumi::ui::zeigeMenue(menu, event->globalPos());
        return;
    }
    if (tempoMenu(*event)) return;  // SPT-5: Delete point, Ramp shape, Clear tempo
    if (overlayMenu(*event)) return;  // Stage 28g: Delete point, Clear …, back to the clips
    const int channel = channelAt(place.y());
    if (channel >= 0 && place.x() < headerWidth())
    {
        // at the channel name
        const Channel& k = m_loop.channels[static_cast<std::size_t>(channel)];
        menu.addAction(tr("Rename channel..."), this, [this, channel, name = k.name] {
            bool ok = false;
            const QString fresh = lumi::ui::frageText(this, tr("Rename channel"), tr("Name:"), name, &ok);
            if (ok) renameChannel(channel, fresh);
        });
        // 7b a: as in the composer — also by dragging the name
        QAction* high = menu.addAction(tr("Move channel up"), this, [this, channel] { shiftChannel(channel, channel - 1); });
        high->setObjectName(QStringLiteral("loopMoveChannelUp"));
        high->setEnabled(channel > 0);
        QAction* down =
            menu.addAction(tr("Move channel down"), this, [this, channel] { shiftChannel(channel, channel + 1); });
        down->setObjectName(QStringLiteral("loopMoveChannelDown"));
        down->setEnabled(channel + 1 < static_cast<int>(m_loop.channels.size()));
        menu.addAction(k.an ? tr("Turn channel off") : tr("Turn channel on"), this,
                       [this, channel, an = k.an] { setChannelOn(channel, !an); });
        menu.addAction(tr("Delete channel"), this, [this, channel] { removeChannel(channel); });
        // Stage 33 (PE1, PE3 b): the channel with all clips and their patterns as a file
        menu.addSeparator();
        menu.addAction(tr("Export track..."), this, [this, channel] { (void)exportChannelToFile(channel); })
            ->setObjectName(QStringLiteral("loopExportTrack"));
        // Stage 35f (ME1 a): the same channel as a MIDI file
        menu.addAction(tr("Export track as MIDI..."), this, [this, channel] { Q_EMIT midiExportRequested(channel); })
            ->setObjectName(QStringLiteral("loopExportTrackMidi"));
        lumi::ui::zeigeMenue(menu, event->globalPos());
        return;
    }

    int clipChannel = -1;
    int clip = -1;
    if (gripAt(place, &clipChannel, &clip) != Handle::None)
    {
        // the right click on one of several marked clips leaves the
        // marks in place: Duplicate and Delete then apply to all of them
        const bool group = m_group.size() > 1 && isMarked(clipChannel, clip);
        if (group)
        {
            m_channel = clipChannel;
            m_clip = clip;
            update();
            Q_EMIT selectionChanged();
        }
        else
            select(clipChannel, clip);
        const int number = static_cast<int>(m_group.size());
        // the base belongs to one clip: with several these entries are grayed out
        menu.addAction(tr("Edit base"), this, [this] { (void)editBase(); })->setEnabled(!group);
        menu.addAction(tr("Make new base and edit"), this, [this] { (void)newBaseAndEdit(); })
            ->setEnabled(!group);
        // the effects apply to all marked ones (decision Patrik S113, E2 b)
        menu.addAction(group ? tr("Effects of %1 clips...").arg(number) : tr("Effects..."), this,
                       [this] { (void)requestEffects(); });
        // Stage 30c (WX6 a): a clip as WAV — only one
        QAction* exportAction = menu.addAction(tr("Export audio..."), this, [this] { (void)requestExport(); });
        exportAction->setObjectName(QStringLiteral("loopClipExportAudio"));
        exportAction->setEnabled(!group);
        // Stage 30g (FZ4 a B): if all marked ones are frozen, "Unfreeze"; otherwise "Freeze"
        const bool allFrozen = std::all_of(m_group.begin(), m_group.end(), [this](const ClipPlace& place) {
            const int nr = findClip(m_loop, place);
            return nr >= 0 && !m_loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(nr)].frozen.isEmpty();
        });
        QString freezeEntry = allFrozen ? (group ? tr("Unfreeze %1 clips").arg(number) : tr("Unfreeze clip"))
                                                : (group ? tr("Freeze %1 clips").arg(number) : tr("Freeze clip"));
        // Stage 30h (FZ5 a C): a clip with an hourglass states its time
        if (!group && !allFrozen)
        {
            const FreezeMarker marker =
                freezeMarker(clipChannel, m_loop.channels[static_cast<std::size_t>(clipChannel)].clips[static_cast<std::size_t>(clip)].startBar);
            if (marker.showTime)
                freezeEntry = tr("Freeze clip (%1%2 s to compute)")
                                    .arg(marker.estimated ? QStringLiteral("~") : QString())
                                    .arg(marker.shownS(), 0, 'f', 1);
        }
        QAction* freeze = menu.addAction(freezeEntry, this, [this, in = !allFrozen] { (void)requestFreeze(in); });
        freeze->setObjectName(QStringLiteral("loopClipFreeze"));
        // Stage 15k-2 (WV7 a): a drum or instrument clip becomes a wave clip; after Bounce back or anew
        {
            const int start = m_loop.channels[static_cast<std::size_t>(clipChannel)].clips[static_cast<std::size_t>(clip)].startBar;
            const Pattern* basis =
                m_loop.findPattern(m_loop.channels[static_cast<std::size_t>(clipChannel)].clips[static_cast<std::size_t>(clip)].pattern);
            if (basis != nullptr && basis->art == PatternKind::Wave && hasSource(*basis))
            {
                QAction* again = menu.addAction(tr("Bounce again"), this,
                                                  [this, clipChannel, start] { Q_EMIT bounceRequested(clipChannel, start, true); });
                again->setObjectName(QStringLiteral("loopBounceAgain"));
                again->setEnabled(!group);
                QAction* back = menu.addAction(tr("Revert to source"), this,
                                                  [this, clipChannel, start] { Q_EMIT sourceRequested(clipChannel, start); });
                back->setObjectName(QStringLiteral("loopRevertToSource"));
                back->setEnabled(!group);
            }
            else if (basis != nullptr && basis->art != PatternKind::Wave)
            {
                QAction* bounce = menu.addAction(tr("Bounce to wave clip"), this,
                                                 [this, clipChannel, start] { Q_EMIT bounceRequested(clipChannel, start, false); });
                bounce->setObjectName(QStringLiteral("loopBounce"));
                bounce->setEnabled(!group);
            }
        }
        // Stage 33 (PE1, LC1 a): the base or the clip as a file — only one
        QAction* exportPatternAction =
            menu.addAction(tr("Export pattern..."), this, [this, clipChannel, clip] { (void)exportPatternToFile(clipChannel, clip); });
        exportPatternAction->setObjectName(QStringLiteral("loopExportPattern"));
        exportPatternAction->setEnabled(!group);
        QAction* exportClip =
            menu.addAction(tr("Export clip..."), this, [this, clipChannel, clip] { (void)exportClipToFile(clipChannel, clip); });
        exportClip->setObjectName(QStringLiteral("loopExportClip"));
        exportClip->setEnabled(!group);
        menu.addSeparator();
        menu.addAction(group ? tr("Duplicate %1 clips").arg(number) : tr("Duplicate"), this,
                       [this] { (void)duplicateSelection(); });
        QAction* rename = menu.addAction(tr("Rename base..."), this, [this] {
            const LoopClip* selected = selection();
            if (selected == nullptr) return;
            bool ok = false;
            const QString fresh = lumi::ui::frageText(this, tr("Rename base"), tr("Name:"), selected->pattern, &ok);
            if (ok) (void)renameBase(fresh);
        });
        rename->setEnabled(!group);
        menu.addAction(group ? tr("Delete %1 clips").arg(number) : tr("Delete"), this,
                       [this] { (void)deleteSelection(); });
        // Stage 28e: remove the curve of this clip; stage 28g (Ü1 a): it is edited in the overlay
        menu.addSeparator();
        const bool curve =
            !m_loop.channels[static_cast<std::size_t>(clipChannel)].clips[static_cast<std::size_t>(clip)].expression.empty();
        menu.addAction(tr("Clear expression"), this, [this, clipChannel, clip] { (void)clearExpression(clipChannel, clip); })
            ->setEnabled(!group && curve);
        for (const ClipCurve& k : clipCurves())
            menu.addAction(tr("Edit %1 (%2)").arg(k.name.toLower(), QKeySequence(k.key).toString()), this,
                           [this, id = k.id] { setOverlay(id); })
                ->setObjectName(QStringLiteral("loopOverlay_%1").arg(k.id));
    }
    else
    {
        if (channel >= 0)
        {
            const int bar = barAt(place.x());
            QAction* fresh = menu.addAction(tr("New drumkit clip"), this, [this, channel, bar] { (void)newClip(channel, bar); });
            fresh->setEnabled(isFree(m_loop, channel, bar, kBarsNew));
            QAction* instrument = menu.addAction(tr("New instrument clip"), this, [this, channel, bar] {
                (void)newClip(channel, bar, PatternKind::Instrument);
            });
            instrument->setEnabled(fresh->isEnabled());
            // Stage 15e (SK15-1 a): an audio file; if there is not enough room, it goes into a new channel
            QAction* wave = menu.addAction(tr("New wave clip..."), this, [this, channel, bar] { (void)newWaveClip(channel, bar); });
            wave->setObjectName(QStringLiteral("loopNewWaveClip"));
            wave->setEnabled(isFree(m_loop, channel, bar, 1));
            // Stage 15k-1 (SK15k-1 a): record along with the running loop, from this bar
            QAction* recording =
                menu.addAction(tr("Record wave clip..."), this, [this, channel, bar] { Q_EMIT waveRecordingRequested(channel, bar); });
            recording->setObjectName(QStringLiteral("loopRecordWaveClip"));
            recording->setEnabled(wave->isEnabled());
            // Stage 33 (PE1, LC1 a): from this bar; without room into a new channel
            menu.addAction(tr("Import pattern..."), this,
                           [this, channel, bar] { (void)importData(ExchangeKind::Pattern, channel, bar); })
                ->setObjectName(QStringLiteral("loopImportPattern"));
            menu.addAction(tr("Import clip..."), this, [this, channel, bar] { (void)importData(ExchangeKind::Clip, channel, bar); })
                ->setObjectName(QStringLiteral("loopImportClip"));
            menu.addSeparator();
        }
        menu.addAction(tr("Add channel"), this, [this] { addChannel(); });
        menu.addAction(tr("Import track..."), this, [this] { (void)importData(ExchangeKind::Lane); })
            ->setObjectName(QStringLiteral("loopImportTrack"));
        // Stage 35d (MI1 a): from the bar under the mouse, can be changed in the window
        menu.addAction(tr("Import MIDI tracks..."), this, [this, bar = std::max(0, barAt(place.x()))] { Q_EMIT midiRequested(bar); })
            ->setObjectName(QStringLiteral("loopImportMidi"));
        menu.addAction(tr("Select all clips"), QKeySequence(Qt::CTRL | Qt::Key_A), this, [this] { markAll(); });
    }
    fuelleZoomMenue(menu);
    lumi::ui::zeigeMenue(menu, event->globalPos());
}

}  // namespace lumi::loop
