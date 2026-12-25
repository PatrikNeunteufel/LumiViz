/**
 * @file DrumEditor.cpp
 * @brief Loop: the drum editor — the step grid of a basis (stage 6b)
 */

#include "loop/DrumEditor.hpp"

#include "loop/RecordingWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/KitWindow.hpp"
#include "loop/SoundSelection.hpp"
#include "loop/Kit.hpp"  // librarySounds
#include "loop/GridRow.hpp"
#include "loop/Sample.hpp"
#include "loop/SamplePrompt.hpp"
#include "loop/SignalPath.hpp"  // deviationColor: the hint color
#include "UI/widgets/Axis.hpp"  // zoom like the timeline (E-Z1 a)
#include "UI/widgets/OperationHelp.hpp"  // showMenu, askText: can be intercepted in tests
#include "UI/widgets/PresetTypeIcons.hpp"  // fileKindIcon

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

namespace lumi::loop
{

namespace
{

const char* const kSampleFolder = "loop/lastSampleDir";
const char* const kRightClickDeletes = "loop/drumRightClickDeletes";
const char* const kKitAllRoles = "loop/kitAddAllRoles";        ///< K10 a
const char* const kKitRemoveEmpty = "loop/kitRemoveEmpty";    ///< K10 a
const char* const kGeometry = "loop/drumEditorGeometry";  ///< a path of the window placement: never goes into an export

bool& geometryRemembered()
{
    static bool on = true;
    return on;
}

const char* const kTrackIndex = "spur";
constexpr int kSoundWidth = 124;    ///< the selection "Sound" — wide enough for the title of an instrument
constexpr int kMoreWidth = 22;      ///< the button "…" of an instrument track
constexpr int kRoleWidth = 64;     ///< the label Role (stage 21b)
constexpr int kColumnWidth = 438;  ///< the header rows of the tracks, left of the grid
constexpr int kBorder = 4;             ///< before the first and after the last step

}  // namespace

// =============================================================================
// StepGrid
// =============================================================================

StepGrid::StepGrid(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("loopSteps"));
    setFocusPolicy(Qt::StrongFocus);  // Ctrl+C, arrow keys: the keys apply to the grid
}

void StepGrid::setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat)
{
    m_pattern = pattern;
    m_beats = std::max(1, beatsPerBar);
    m_perBeat = std::max(1, stepsPerBeat);
    m_drag = Drag::None;
    // the marks stay where their steps still exist (shorter pattern, fewer tracks)
    const int number = steps();
    const int trackCount = static_cast<int>(m_pattern.lanes.size());
    m_markers.erase(std::remove_if(m_markers.begin(), m_markers.end(),
                                  [number, trackCount](const StepPlace& place) {
                                      return place.lane >= trackCount || place.step >= number;
                                  }),
                   m_markers.end());
    m_insertMarker = std::clamp(m_insertMarker, 0, number);
    m_playhead = std::clamp(m_playhead, 0, std::max(0, number - 1));
    // if the version that comes back is not the one the move produced, it starts over
    if (m_moveValid && m_pattern.rows != m_moveResult.rows) m_moveValid = false;
    if (m_track >= static_cast<int>(m_pattern.lanes.size())) m_track = static_cast<int>(m_pattern.lanes.size()) - 1;
    if (m_track < 0 && !m_pattern.lanes.empty()) m_track = 0;
    resize(sizeHint());
    updateGeometry();
    update();
}

void StepGrid::setTrack(int track)
{
    if (track < 0 || track >= static_cast<int>(m_pattern.lanes.size()) || track == m_track) return;
    m_track = track;
    update();
}

void StepGrid::setMarker(double step)
{
    if (step == m_marker) return;
    m_marker = step;
    update();
}

void StepGrid::setSecondaryMarkers(std::vector<double> steps)
{
    if (steps == m_secondaryMarkers) return;
    m_secondaryMarkers = std::move(steps);
    update();
}

int StepGrid::steps() const
{
    return m_pattern.bars * m_beats * m_perBeat;
}

int StepGrid::xFromStep(int step) const
{
    return kBorder + step * (stepWidth() + kStepGap) + (step / m_perBeat) * kBeatGap;
}

int StepGrid::stepAt(int x) const
{
    const int beatWidth = m_perBeat * (stepWidth() + kStepGap) + kBeatGap;
    if (x < kBorder) return -1;
    const int strike = (x - kBorder) / beatWidth;
    const int rest = (x - kBorder) - strike * beatWidth;
    const int part = rest / (stepWidth() + kStepGap);
    if (part >= m_perBeat || rest % (stepWidth() + kStepGap) >= stepWidth()) return -1;  // a gap
    const int step = strike * m_perBeat + part;
    return step < steps() ? step : -1;
}

// --- Zoom (decision Patrik E-Z1 a, S135) ----------------------------------------

double StepGrid::stepExtent() const
{
    return m_stepWidth + kStepGap + static_cast<double>(kBeatGap) / std::max(1, m_perBeat);
}

void StepGrid::zoomTime(double factor, int fixedX)
{
    const double fresh = std::clamp(m_stepWidth * factor, kStepWidthMin, kStepWidthMax);
    if (fresh == m_stepWidth) return;
    // the position under fixedX in steps (with fraction), before and after in the grid
    const double position = std::max(0.0, (fixedX - kBorder) / stepExtent());
    m_stepWidth = fresh;
    const int after = kBorder + static_cast<int>(std::lround(position * stepExtent()));
    resize(sizeHint());
    updateGeometry();
    update();
    Q_EMIT zoomed(fixedX, after);
}

void StepGrid::setRowPercent(int percent)
{
    const int fresh = std::clamp(percent, kRowPercentMin, lumi::ui::Axis::kHeightMax);
    if (fresh == m_rowPercent) return;
    m_rowPercent = fresh;
    resize(sizeHint());
    updateGeometry();
    update();
    Q_EMIT heightChanged();
}

void StepGrid::fitTo(int viewWidth)
{
    // so wide that all steps fit with space and margin
    const int number = std::max(1, steps());
    const int beats = (number + m_perBeat - 1) / std::max(1, m_perBeat);
    const double free = viewWidth - 2.0 * kBorder - static_cast<double>(beats) * kBeatGap;
    m_stepWidth = std::clamp(std::floor(free / number) - kStepGap, kStepWidthMin, kStepWidthMax);
    const bool higher = m_rowPercent != 100;
    m_rowPercent = 100;
    resize(sizeHint());
    updateGeometry();
    update();
    Q_EMIT zoomed(0, 0);
    if (higher) Q_EMIT heightChanged();
}

void StepGrid::wheelEvent(QWheelEvent* event)
{
    const Qt::KeyboardModifiers keys =
        event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    const int notches = event->angleDelta().y() != 0 ? event->angleDelta().y() : event->angleDelta().x();
    const bool time = keys == Qt::ControlModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    const bool height = keys == Qt::AltModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    if (notches == 0 || (!time && !height))
    {
        event->ignore();  // the wheel alone and Shift+wheel scroll the area in which the grid lies
        return;
    }
    if (time)
        zoomTime(std::pow(lumi::ui::Axis::kZoomStep, notches / 120.0), static_cast<int>(event->position().x()));
    if (height)
    {
        // the height goes in whole steps: a fine wheel accumulates until it is one notch
        m_wheelRest += notches;
        const int whole = m_wheelRest / 120;
        m_wheelRest -= whole * 120;
        if (whole != 0) setRowPercent(m_rowPercent + whole * lumi::ui::Axis::kHeightStep);
        lumi::ui::Axis::detachAltFromMenu(*event);
    }
    event->accept();
}

int StepGrid::loudnessTop() const
{
    return kHeaderHeight + static_cast<int>(m_pattern.lanes.size()) * rowHeight() + kGapHeight;
}

QSize StepGrid::sizeHint() const
{
    return {xFromStep(steps()) + kBorder, loudnessTop() + kLoudnessHeight};
}

void StepGrid::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    const QColor text = pal.color(QPalette::Text);
    QColor soft = text;
    soft.setAlpha(130);
    QColor cell = text;
    QColor on = pal.color(QPalette::Highlight);
    const int number = steps();
    const int perBar = m_beats * m_perBeat;
    const int tracks = static_cast<int>(m_pattern.lanes.size());

    // --- the header: the bars
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    p.setPen(soft);
    for (int bar = 0; bar < m_pattern.bars; ++bar)
        p.drawText(QRect(xFromStep(bar * perBar), 0, 80, kHeaderHeight), Qt::AlignLeft | Qt::AlignVCenter,
                   tr("Bar %1").arg(bar + 1));
    p.setFont(font());

    // --- the clicked track: its row slightly highlighted
    if (m_track >= 0 && m_track < tracks)
    {
        QColor row = on;
        row.setAlpha(28);
        p.fillRect(QRect(0, yFromTrack(m_track), width(), rowHeight()), row);
    }

    // --- the steps: every second beat brighter; a set step as
    //     strong as it is loud
    p.setPen(Qt::NoPen);
    for (int s = 0; s < tracks; ++s)
    {
        const std::vector<double>& row = m_pattern.rows[static_cast<std::size_t>(s)];
        const bool muted = m_pattern.lanes[static_cast<std::size_t>(s)].muted;
        for (int i = 0; i < number && i < static_cast<int>(row.size()); ++i)
        {
            const QRect r(xFromStep(i), yFromTrack(s) + 4, stepWidth(), rowHeight() - 8);
            const double value = row[static_cast<std::size_t>(i)];
            if (value > 0.0)
            {
                QColor color = muted ? text : on;
                color.setAlphaF((muted ? 0.2 : 0.35) + (muted ? 0.25 : 0.65) * value);
                p.setBrush(color);
            }
            else
            {
                cell.setAlpha((i / m_perBeat) % 2 == 0 ? 58 : 24);
                p.setBrush(cell);
            }
            p.drawRoundedRect(r, 2, 2);
        }
    }

    // --- the marks: a bright border around every marked step
    if (!m_markers.empty())
    {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(text, 1.6));
        for (const StepPlace& place : m_markers)
            p.drawRoundedRect(QRect(xFromStep(place.step), yFromTrack(place.lane) + 4, stepWidth(), rowHeight() - 8)
                                  .adjusted(-1, -1, 1, 1),
                              2, 2);
        p.setPen(Qt::NoPen);
    }

    // --- the playhead (B4 b): Play pattern starts there — green, in the header and as a line
    if (tracks > 0)
    {
        const int x = xFromStep(m_playhead) - 2;
        const QColor green(80, 200, 120);
        p.setPen(QPen(green, 1.2));
        p.drawLine(x, 8, x, yFromTrack(tracks));
        p.setPen(Qt::NoPen);
        p.setBrush(green);
        const QPoint flag[3] = {QPoint(x, 1), QPoint(x + 8, 5), QPoint(x, 9)};
        p.drawPolygon(flag, 3);
    }

    // --- the insertion marker: Ctrl+V lands there
    if (tracks > 0)
    {
        const int x = xFromStep(m_insertMarker) - 2;
        QColor marker = on.lighter(150);
        p.setPen(QPen(marker, 1.4, Qt::DashLine));
        p.drawLine(x, 2, x, yFromTrack(tracks));
        p.setPen(Qt::NoPen);
        p.setBrush(marker);
        const QPoint peak[3] = {QPoint(x - 4, 1), QPoint(x + 4, 1), QPoint(x, 7)};
        p.drawPolygon(peak, 3);
    }

    // --- the volume per step of the clicked track
    const int top = loudnessTop();
    p.setPen(soft);
    p.drawLine(0, top + kLoudnessHeight - 1, width(), top + kLoudnessHeight - 1);
    p.setPen(Qt::NoPen);
    if (m_track >= 0 && m_track < tracks)
    {
        const std::vector<double>& row = m_pattern.rows[static_cast<std::size_t>(m_track)];
        for (int i = 0; i < number && i < static_cast<int>(row.size()); ++i)
        {
            const double value = row[static_cast<std::size_t>(i)];
            if (value <= 0.0) continue;
            const int high = std::max(2, static_cast<int>(value * (kLoudnessHeight - 6) + 0.5));
            p.setBrush(on);
            p.drawRect(QRect(xFromStep(i), top + kLoudnessHeight - 1 - high, stepWidth(), high));
        }
    }

    // --- W8 a (S130): the positions of the softer clips of the same loop in the composer, paler
    p.setPen(QPen(QColor(255, 90, 70, 120), 2.0));
    for (const double beside : m_secondaryMarkers)
    {
        if (beside < 0.0 || beside >= number) continue;
        const int whole = static_cast<int>(beside);
        const int x = xFromStep(whole) + static_cast<int>((beside - whole) * (stepWidth() + kStepGap));
        p.drawLine(x, 0, x, height());
    }
    // --- the playback marker
    if (m_marker >= 0.0 && m_marker < number)
    {
        const int whole = static_cast<int>(m_marker);
        const int x = xFromStep(whole) + static_cast<int>((m_marker - whole) * (stepWidth() + kStepGap));
        p.setPen(QPen(QColor(255, 90, 70), 2.0));
        p.drawLine(x, 0, x, height());
    }
}

void StepGrid::paintAt(QPoint place)
{
    const int step = stepAt(place.x());
    if (step < 0 || m_dragTrack < 0 || m_dragTrack >= static_cast<int>(m_pattern.rows.size())) return;
    std::vector<double>& row = m_pattern.rows[static_cast<std::size_t>(m_dragTrack)];
    if (step >= static_cast<int>(row.size())) return;
    double& value = row[static_cast<std::size_t>(step)];
    switch (m_drag)
    {
        case Drag::Set:
            if (value <= 0.0) value = 1.0;  // a new step starts at full volume
            break;
        case Drag::Delete:
            value = 0.0;
            break;
        case Drag::Loudness:
        {
            const double height = 1.0 - static_cast<double>(place.y() - loudnessTop() - 3) / (kLoudnessHeight - 6);
            // at the very bottom the step is off
            value = height < 0.04 ? 0.0 : std::clamp(std::round(height * 100.0) / 100.0, 0.0, 1.0);
            break;
        }
        case Drag::Frame:  // only marks, does not paint
        case Drag::None:
            return;
    }
    update();
}

int StepGrid::stepNear(int x) const
{
    const int number = steps();
    if (number <= 0) return 0;
    for (int i = 0; i < number; ++i)
        if (x < xFromStep(i) + stepWidth() + kStepGap) return i;
    return number - 1;
}

int StepGrid::trackNear(int y) const
{
    const int tracks = static_cast<int>(m_pattern.lanes.size());
    if (tracks == 0) return -1;
    return std::clamp((y - kHeaderHeight) / rowHeight(), 0, tracks - 1);
}

bool StepGrid::isMarked(int track, int step) const
{
    return std::find(m_markers.begin(), m_markers.end(), StepPlace{track, step}) != m_markers.end();
}

void StepGrid::mark(const std::vector<StepPlace>& places)
{
    const int number = steps();
    const int tracks = static_cast<int>(m_pattern.lanes.size());
    std::vector<StepPlace> fresh;
    for (const StepPlace& place : places)
        if (place.lane >= 0 && place.lane < tracks && place.step >= 0 && place.step < number &&
            std::find(fresh.begin(), fresh.end(), place) == fresh.end())
            fresh.push_back(place);
    if (fresh == m_markers) return;
    m_markers = std::move(fresh);
    update();
    Q_EMIT selectionChanged();
}

void StepGrid::toggleMark(int track, int step)
{
    std::vector<StepPlace> fresh = m_markers;
    const auto slot = std::find(fresh.begin(), fresh.end(), StepPlace{track, step});
    if (slot == fresh.end())
        fresh.push_back({track, step});
    else
        fresh.erase(slot);
    mark(fresh);
}

void StepGrid::markAll()
{
    std::vector<StepPlace> all;
    for (int track = 0; track < static_cast<int>(m_pattern.lanes.size()); ++track)
        for (int step = 0; step < steps(); ++step) all.push_back({track, step});
    mark(all);
}

void StepGrid::setPlayhead(int step)
{
    const int fresh = std::clamp(step, 0, std::max(0, steps() - 1));
    if (fresh == m_playhead) return;
    m_playhead = fresh;
    update();
    Q_EMIT playheadSelected(m_playhead);
}

void StepGrid::setInsertMarker(int step)
{
    const int fresh = std::clamp(step, 0, steps());
    if (fresh == m_insertMarker) return;
    m_insertMarker = fresh;
    update();
    Q_EMIT selectionChanged();
}

void StepGrid::frameTo(QPoint place)
{
    const int track = trackNear(place.y());
    if (track < 0) return;
    const int step = stepNear(place.x());
    std::vector<StepPlace> places = m_beforeFrame;
    for (int s = std::min(track, m_frameStart.lane); s <= std::max(track, m_frameStart.lane); ++s)
        for (int i = std::min(step, m_frameStart.step); i <= std::max(step, m_frameStart.step); ++i)
            places.push_back({s, i});
    mark(places);
}

void StepGrid::apply(const Pattern& fresh, const std::vector<StepPlace>& markers, const QString& what)
{
    const bool different = fresh.rows != m_pattern.rows;
    m_pattern = fresh;
    m_markers = markers;
    update();
    Q_EMIT selectionChanged();
    if (different) Q_EMIT changed(m_pattern, what);
}

bool StepGrid::copy()
{
    const StepCopy copy = copySteps(m_pattern, m_markers);
    if (copy.empty()) return false;
    m_copy = copy;
    m_copyTrack = startOf(m_markers).lane;
    m_message.clear();
    Q_EMIT selectionChanged();  // Paste is possible now
    return true;
}

bool StepGrid::cutOut()
{
    if (!copy()) return false;
    return clearMarked();
}

bool StepGrid::clearMarked()
{
    Pattern fresh = m_pattern;
    if (!clearSteps(fresh, m_markers)) return false;
    m_message.clear();
    m_moveValid = false;
    apply(fresh, m_markers, tr("Clear steps"));
    return true;
}

bool StepGrid::insertAt(StepPlace target, bool replace)
{
    if (m_copy.empty()) return false;
    Pattern fresh = m_pattern;
    std::vector<StepPlace> inserted;
    const int withoutRoom = insertSteps(fresh, m_copy, target, replace, &inserted);
    // drop nothing silently: say what did not fit
    m_message = withoutRoom > 0 ? tr("%n step(s) did not fit into the pattern", nullptr, withoutRoom) : QString();
    m_moveValid = false;
    if (inserted.empty())
    {
        Q_EMIT selectionChanged();
        return false;
    }
    apply(fresh, inserted, replace ? tr("Paste steps") : tr("Paste steps, keep existing"));
    return true;
}

bool StepGrid::paste(bool replace)
{
    if (!insertAt({m_copyTrack, m_insertMarker}, replace)) return false;
    // the marker moves on: another Ctrl+V fills the next section
    setInsertMarker(m_insertMarker + m_copy.steps);
    return true;
}

bool StepGrid::duplicate()
{
    const StepCopy copy = copySteps(m_pattern, m_markers);
    if (copy.empty()) return false;
    const StepPlace start = startOf(m_markers);
    Pattern fresh = m_pattern;
    std::vector<StepPlace> inserted;
    const int withoutRoom = insertSteps(fresh, copy, {start.lane, start.step + copy.steps}, true, &inserted);
    m_message = withoutRoom > 0 ? tr("%n step(s) did not fit into the pattern", nullptr, withoutRoom) : QString();
    m_moveValid = false;
    if (inserted.empty())
    {
        Q_EMIT selectionChanged();
        return false;
    }
    apply(fresh, inserted, tr("Duplicate steps"));
    return true;
}

bool StepGrid::moveMarked(int trackOffset, int stepOffset, bool wrapAround)
{
    if (m_markers.empty()) return false;
    // a sequence of keys counts from the state at the first press: so what
    // the selection passes over on the way stays
    if (!m_moveValid || m_moveWrapAround != wrapAround || m_markers != m_moveMarkers ||
        m_pattern.rows != m_moveResult.rows)
    {
        m_moveBase = m_pattern;
        m_movePlaces = m_markers;
        m_moveTrack = 0;
        m_moveStep = 0;
        m_moveWrapAround = wrapAround;
    }
    const int totalTrack = m_moveTrack + trackOffset;
    const int totalStep = wrapAround ? (m_moveStep + stepOffset) % std::max(1, steps())
                                    : m_moveStep + stepOffset;
    Pattern fresh = m_moveBase;
    std::vector<StepPlace> places = m_movePlaces;
    if (totalTrack != 0 || totalStep != 0)
    {
        const bool worked = wrapAround ? rotateSteps(fresh, places, totalStep, steps())
                                  : shiftSteps(fresh, places, totalTrack, totalStep);
        if (!worked) return false;  // at the edge: nothing moves (V3 a)
    }
    m_moveTrack = totalTrack;
    m_moveStep = totalStep;
    m_moveResult = fresh;
    m_moveMarkers = places;
    m_moveValid = true;
    m_message.clear();
    apply(fresh, places, wrapAround ? tr("Rotate steps") : tr("Move steps"));
    return true;
}

bool StepGrid::shift(int trackOffset, int stepOffset)
{
    return moveMarked(trackOffset, stepOffset, false);
}

bool StepGrid::rotate(int stepOffset)
{
    return moveMarked(0, stepOffset, true);
}

bool StepGrid::clearStep(StepPlace place)
{
    Pattern fresh = m_pattern;
    if (!clearSteps(fresh, {place})) return false;
    m_message.clear();
    m_moveValid = false;
    apply(fresh, m_markers, tr("Clear step"));
    return true;
}

void StepGrid::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::RightButton)
    {
        // With the check box "Right-click deletes" a right-click switches a set step
        // off immediately. Otherwise — and on one of several marked steps or on an
        // empty one — the menu opens.
        m_rightClickDeleted = false;
        setFocus(Qt::MouseFocusReason);
        const QPoint where = event->position().toPoint();
        if (!m_rightClickDeletes || where.y() < kHeaderHeight || where.y() >= loudnessTop()) return;
        const int track = (where.y() - kHeaderHeight) / rowHeight();
        const int step = stepAt(where.x());
        if (track >= static_cast<int>(m_pattern.lanes.size()) || step < 0) return;
        if (m_markers.size() > 1 && isMarked(track, step)) return;
        m_rightClickDeleted = clearStep({track, step});
        return;
    }
    if (event->button() != Qt::LeftButton) return;
    setFocus(Qt::MouseFocusReason);
    const QPoint place = event->position().toPoint();
    const int tracks = static_cast<int>(m_pattern.lanes.size());
    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;
    const bool ctrl = (event->modifiers() & Qt::ControlModifier) != 0;
    if (place.y() >= loudnessTop())
    {
        if (m_track < 0 || m_track >= tracks) return;
        m_drag = Drag::Loudness;
        m_dragTrack = m_track;
        m_beforeDrag = m_pattern;
        paintAt(place);
        return;
    }
    if (place.y() < kHeaderHeight)
    {
        // the row of bars (B4 b): a click sets the playhead, Shift+click the insertion marker
        const int number = steps();
        if (shift)
            setInsertMarker(number > 0 && place.x() >= xFromStep(number - 1) + stepWidth() ? number : stepNear(place.x()));
        else
        {
            const int step = stepNear(place.x());
            if (step == m_playhead)
                Q_EMIT playheadSelected(m_playhead);  // the same step once more: jump there again
            else
                setPlayhead(step);
        }
        return;
    }
    const int track = (place.y() - kHeaderHeight) / rowHeight();
    if (track >= tracks)
    {
        mark({});  // a click into empty space clears the marks
        return;
    }
    if (shift)
    {
        // a frame: the whole area is marked, its empty steps too
        m_drag = Drag::Frame;
        m_frameStart = {track, stepNear(place.x())};
        m_beforeFrame = ctrl ? m_markers : std::vector<StepPlace>{};
        frameTo(place);
        return;
    }
    if (ctrl)
    {
        if (const int step = stepAt(place.x()); step >= 0) toggleMark(track, step);
        return;
    }
    if (track != m_track)
    {
        m_track = track;
        update();
        Q_EMIT trackSelected(track);
    }
    const int step = stepAt(place.x());
    if (step < 0) return;
    const std::vector<double>& row = m_pattern.rows[static_cast<std::size_t>(track)];
    if (step >= static_cast<int>(row.size())) return;
    m_drag = row[static_cast<std::size_t>(step)] > 0.0 ? Drag::Delete : Drag::Set;
    m_dragTrack = track;
    m_beforeDrag = m_pattern;
    paintAt(place);
}

void StepGrid::mouseMoveEvent(QMouseEvent* event)
{
    if (m_drag == Drag::None || !(event->buttons() & Qt::LeftButton)) return;
    if (m_drag == Drag::Frame)
        frameTo(event->position().toPoint());
    else
        paintAt(event->position().toPoint());
}

void StepGrid::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_drag == Drag::None) return;
    const Drag tension = m_drag;
    m_drag = Drag::None;
    if (tension == Drag::Frame) return;  // marking does not change the pattern
    if (m_pattern == m_beforeDrag) return;
    m_moveValid = false;
    Q_EMIT changed(m_pattern, tension == Drag::Loudness ? tr("Change step volume") : tr("Edit steps"));
}

void StepGrid::keyPressEvent(QKeyEvent* event)
{
    const Qt::KeyboardModifiers keys = event->modifiers() & ~Qt::KeypadModifier;
    const bool ctrlOnly = keys == Qt::ControlModifier;
    switch (event->key())
    {
        case Qt::Key_C:
            if (ctrlOnly && copy()) return;
            break;
        case Qt::Key_X:
            if (ctrlOnly && cutOut()) return;
            break;
        case Qt::Key_V:
            // with Shift as well: only add, what is set at the target stays
            if (ctrlOnly || keys == (Qt::ControlModifier | Qt::ShiftModifier))
            {
                (void)paste(ctrlOnly);
                return;
            }
            break;
        case Qt::Key_D:
            if (ctrlOnly)
            {
                (void)duplicate();
                return;
            }
            break;
        case Qt::Key_A:
            if (ctrlOnly)
            {
                markAll();
                return;
            }
            break;
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            if (!m_markers.empty())
            {
                (void)clearMarked();
                return;
            }
            break;
        case Qt::Key_Escape:
            if (!m_markers.empty())
            {
                mark({});
                return;
            }
            break;
        case Qt::Key_Left:
        case Qt::Key_Right:
        {
            if (m_markers.empty()) break;
            const int direction = event->key() == Qt::Key_Left ? -1 : 1;
            if (keys == Qt::AltModifier)
                (void)rotate(direction);  // in a circle (request Patrik S113)
            else if (keys == Qt::NoModifier)
                (void)shift(0, direction);
            else
                break;
            return;
        }
        case Qt::Key_Up:
        case Qt::Key_Down:
            if (m_markers.empty() || keys != Qt::NoModifier) break;
            (void)shift(event->key() == Qt::Key_Up ? -1 : 1, 0);
            return;
        default:
            break;
    }
    QWidget::keyPressEvent(event);
}

void StepGrid::contextMenuEvent(QContextMenuEvent* event)
{
    // the right-click has just cleared a step: no menu on top of that
    if (m_rightClickDeleted)
    {
        m_rightClickDeleted = false;
        return;
    }
    const int track = trackNear(event->pos().y());
    if (track < 0) return;
    const StepPlace here{track, stepNear(event->pos().x())};
    const bool anything = !m_markers.empty();
    const bool isSet = m_pattern.rows[static_cast<std::size_t>(here.lane)][static_cast<std::size_t>(here.step)] > 0.0;
    QMenu menu(this);
    menu.addAction(tr("Copy"), QKeySequence(Qt::CTRL | Qt::Key_C), this, [this] { (void)copy(); })->setEnabled(anything);
    menu.addAction(tr("Cut"), QKeySequence(Qt::CTRL | Qt::Key_X), this, [this] { (void)cutOut(); })
        ->setEnabled(anything);
    menu.addAction(tr("Paste here"), this, [this, here] { (void)insertAt(here, true); })->setEnabled(hasCopy());
    menu.addAction(tr("Paste and keep existing steps"), this, [this, here] { (void)insertAt(here, false); })
        ->setEnabled(hasCopy());
    menu.addAction(tr("Duplicate"), QKeySequence(Qt::CTRL | Qt::Key_D), this, [this] { (void)duplicate(); })
        ->setEnabled(anything);
    // delete: the marked ones — without marks the step under the mouse
    if (anything)
        menu.addAction(tr("Clear steps"), QKeySequence(Qt::Key_Delete), this, [this] { (void)clearMarked(); });
    else
        menu.addAction(tr("Clear this step"), this, [this, here] { (void)clearStep(here); })->setEnabled(isSet);
    menu.addSeparator();
    menu.addAction(tr("Select all"), QKeySequence(Qt::CTRL | Qt::Key_A), this, [this] { markAll(); });
    lumi::ui::showMenu(menu, event->globalPos());
}

// =============================================================================
// DrumEditor
// =============================================================================

DrumEditor::DrumEditor(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopDrumEditor"));
    setupUI();
}

void DrumEditor::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    auto* header = new QHBoxLayout;
    m_basisName = new QLabel(this);
    m_basisName->setObjectName(QStringLiteral("drumBase"));
    m_users = new QLabel(this);
    m_users->setObjectName(QStringLiteral("drumUsers"));
    m_users->setEnabled(false);  // gray: information
    m_bars = new QSpinBox(this);
    m_bars->setObjectName(QStringLiteral("drumBars"));
    m_bars->setRange(kBarsMin, kBarsMax);
    m_bars->setKeyboardTracking(false);
    m_bars->setToolTip(tr("Length of the pattern in bars; its clips grow and shrink with it"));
    // B2 a (S124): when set longer, the new bars repeat the existing ones
    m_repeat = new QCheckBox(tr("Repeat when lengthening"), this);
    m_repeat->setObjectName(QStringLiteral("drumRepeatBars"));
    m_repeat->setToolTip(tr("On: more bars repeat the bars you have — one bar becomes four of the same. Off: "
                                 "the new bars are empty"));
    m_repeat->setChecked(repeatWhenLengthening());
    connect(m_repeat, &QCheckBox::toggled, this, [](bool on) { setRepeatWhenLengthening(on); });
    m_play = new QPushButton(tr("Play pattern"), this);
    m_play->setObjectName(QStringLiteral("drumPlay"));
    m_play->setToolTip(tr("Play only this pattern, in a loop"));
    m_peak = new QLabel(QStringLiteral("–"), this);
    m_peak->setObjectName(QStringLiteral("drumPeak"));
    m_peak->setMinimumWidth(36);
    m_peak->setToolTip(tr("Peak of the mixed loop while it plays; above 1 it clips"));
    // the button Kit (stage 21b, sketch S123): its menu is created when it is opened
    // a button with a menu: it leaves room for its arrow (a QToolButton puts it over the text)
    m_kitButton = new QPushButton(this);
    m_kitButton->setObjectName(QStringLiteral("drumKit"));
    auto* kitMenu = new QMenu(m_kitButton);
    kitMenu->setToolTipsVisible(true);
    m_kitButton->setMenu(kitMenu);
    connect(kitMenu, &QMenu::aboutToShow, this, [this, kitMenu] { fillKitMenu(kitMenu); });
    header->addWidget(new QLabel(tr("Base"), this));
    header->addWidget(m_basisName);
    header->addWidget(m_users);
    header->addStretch(1);
    header->addWidget(m_kitButton);
    header->addSpacing(12);
    // E-Z1 a (S135): Fit — the whole pattern in the width, the tracks at normal height; the
    // tooltip names the gestures as in the timeline (without the middle mouse button)
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("drumFit"));
    fit->setToolTip(tr("The whole pattern in width, the tracks at normal height") + QStringLiteral("\n") +
                    lumi::ui::Axis::zoomGestures().mid(0, 5).join(QLatin1Char('\n')));
    connect(fit, &QPushButton::clicked, this, [this] { m_grid->fitTo(m_scrollArea->viewport()->width()); });
    header->addWidget(fit);
    header->addSpacing(8);
    header->addWidget(new QLabel(tr("Bars"), this));
    header->addWidget(m_bars);
    header->addWidget(m_repeat);
    header->addWidget(m_play);
    // E1 a (S124): the effects of the reference clip on or off — the same switch as in the loop
    m_fx = new QPushButton(QStringLiteral("FX"), this);
    m_fx->setObjectName(QStringLiteral("drumFx"));
    m_fx->setCheckable(true);
    m_fx->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("FX")) + 28);
    connect(m_fx, &QPushButton::clicked, this, [this](bool on) { (void)setEffectsOn(on); });
    header->addWidget(m_fx);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    // why Play pattern is silent right now (stage 29d, TV5 a D): as in the instrument editor
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("drumHint"));
    m_hint->setEnabled(false);  // gray: information
    header->addSpacing(12);
    header->addWidget(m_hint);
    outer->addLayout(header);
    // what the last kit change did (K2 a): matched, without a counterpart, what Add track offers
    m_kitLine = new QLabel(this);
    m_kitLine->setObjectName(QStringLiteral("drumKitMessage"));
    m_kitLine->setEnabled(false);
    m_kitLine->setWordWrap(true);
    m_kitLine->hide();
    outer->addWidget(m_kitLine);

    // Stage 15a (RS1 a, SK15a-1 a): the grid of the loop is only displayed — it is set in the
    // loop panel —, plus the swing offset of this pattern (RS1-1 a)
    m_gridRow = new GridRow(QStringLiteral("drum"), this);
    outer->addWidget(m_gridRow);

    // --- on the left the header rows of the tracks, on the right the grid; only the grid scrolls
    auto* body = new QHBoxLayout;
    body->setSpacing(0);
    auto* column = new QWidget(this);
    column->setFixedWidth(kColumnWidth);
    m_trackColumn = new QVBoxLayout(column);
    m_trackColumn->setContentsMargins(0, 0, 0, 0);
    m_trackColumn->setSpacing(0);
    auto* title = new QWidget(column);
    title->setFixedHeight(StepGrid::kHeaderHeight);
    auto* titleRow = new QHBoxLayout(title);
    titleRow->setContentsMargins(26, 0, 0, 0);
    titleRow->setSpacing(6);
    const auto titleField = [&](const QString& text, int width) {
        auto* field = new QLabel(text, title);
        field->setEnabled(false);
        field->setFixedWidth(width);
        titleRow->addWidget(field);
    };
    titleField(tr("Track"), 70);
    titleField(tr("Role"), kRoleWidth);
    titleField(tr("Sound"), kSoundWidth);
    titleField(QString(), kMoreWidth);  // above the button "…"
    titleField(tr("Vol"), 48);
    titleField(tr("Pan"), 48);
    titleRow->addStretch(1);
    m_trackColumn->addWidget(title);
    // (`buildTracks` attaches the rows of the tracks here)
    auto* newRow = new QWidget(column);
    newRow->setFixedHeight(StepGrid::kGapHeight);
    auto* newLayout = new QHBoxLayout(newRow);
    newLayout->setContentsMargins(0, 2, 0, 2);
    m_newTrack = new QPushButton(tr("Add track"), newRow);
    m_newTrack->setObjectName(QStringLiteral("drumAddTrack"));
    newLayout->addWidget(m_newTrack);
    newLayout->addStretch(1);
    m_trackColumn->addWidget(newRow);
    m_loudnessName = new QLabel(column);
    m_loudnessName->setObjectName(QStringLiteral("drumStepVolume"));
    m_loudnessName->setFixedHeight(StepGrid::kLoudnessHeight);
    m_loudnessName->setEnabled(false);
    m_trackColumn->addWidget(m_loudnessName);
    m_trackColumn->addStretch(1);

    m_grid = new StepGrid;
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);  // long patterns scroll, they do not squeeze
    m_scrollArea->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_scrollArea->setWidget(m_grid);
    body->addWidget(column, 0, Qt::AlignTop);
    body->addWidget(m_scrollArea, 1, Qt::AlignTop);
    outer->addLayout(body);
    // what the * in the label Role means (K11 a) — only while a track carries it
    m_foreignLine = new QLabel(this);
    m_foreignLine->setObjectName(QStringLiteral("drumNotInKit"));
    m_foreignLine->setWordWrap(true);
    {
        QPalette colors = m_foreignLine->palette();
        colors.setColor(QPalette::WindowText, SignalPath::deviationColor(colors));
        m_foreignLine->setPalette(colors);
    }
    m_foreignLine->hide();
    outer->addWidget(m_foreignLine);
    // a pattern without tracks: say how to go on
    m_emptyHint = new QLabel(tr("This pattern has no tracks yet — Add track creates one."), this);
    m_emptyHint->setObjectName(QStringLiteral("drumEmptyHint"));
    m_emptyHint->setEnabled(false);
    m_emptyHint->hide();
    outer->addWidget(m_emptyHint);
    // how to mark several steps — or what is marked and what the keys do
    m_selectionLine = new QLabel(this);
    m_selectionLine->setObjectName(QStringLiteral("drumSelection"));
    m_selectionLine->setEnabled(false);
    m_selectionLine->setWordWrap(true);
    // "Right-click deletes" (Patrik's request S113): on = the right-click clears the
    // step immediately; off = it opens the menu. The app remembers the setting.
    m_rightClickDeletes = new QCheckBox(tr("Right-click deletes"), this);
    m_rightClickDeletes->setObjectName(QStringLiteral("drumRightClickDeletes"));
    m_rightClickDeletes->setToolTip(tr("On: a right-click turns the step under the mouse off at once. Off: it opens the "
                                   "menu, which has an entry for that"));
    m_rightClickDeletes->setChecked(QSettings().value(QLatin1String(kRightClickDeletes), false).toBool());
    auto* selectionRow = new QHBoxLayout;
    selectionRow->addWidget(m_selectionLine, 1);
    selectionRow->addWidget(m_rightClickDeletes, 0, Qt::AlignTop);
    outer->addLayout(selectionRow);
    // where the window is higher than its content, the space stays free at the bottom — otherwise
    // the layout distributes it between header, grid row and tracks
    outer->addStretch(1);

    connect(m_bars, &QSpinBox::valueChanged, this, [this](int bars) { setBars(bars); });
    connect(m_gridRow, &GridRow::offsetChanged, this, &DrumEditor::setSwingOffset);
    connect(m_play, &QPushButton::clicked, this, [this] { Q_EMIT playRequested(!m_playing); });
    connect(m_newTrack, &QPushButton::clicked, this, &DrumEditor::newTrackClicked);
    connect(m_grid, &StepGrid::trackSelected, this, [this](int track) { selectTrack(track); });
    connect(m_grid, &StepGrid::selectionChanged, this, &DrumEditor::showSelection);
    connect(m_grid, &StepGrid::playheadSelected, this, &DrumEditor::playheadSelected);
    // E-Z1 a: zoomed — the position under the mouse stays put in the window
    connect(m_grid, &StepGrid::zoomed, this, [this](int previous, int after) {
        QScrollBar* scrollBar = m_scrollArea->horizontalScrollBar();
        scrollBar->setRange(0, std::max(0, m_grid->width() - m_scrollArea->viewport()->width()));
        scrollBar->setValue(scrollBar->value() + after - previous);
    });
    // E-Z1 a: the tracks higher — the header rows on the left grow along
    connect(m_grid, &StepGrid::heightChanged, this, &DrumEditor::fitTrackHeight);
    m_grid->setRightClickDeletes(m_rightClickDeletes->isChecked());
    connect(m_rightClickDeletes, &QCheckBox::toggled, this, [this](bool on) {
        m_grid->setRightClickDeletes(on);
        QSettings().setValue(QLatin1String(kRightClickDeletes), on);
    });
    connect(m_grid, &StepGrid::changed, this, [this](const Pattern& fresh, const QString& what) {
        Loop version = m_loop;
        Pattern* target = patternIn(version, m_pattern);
        if (target == nullptr) return;
        target->rows = fresh.rows;
        Q_EMIT edited(version, what);
    });
    resize(944, 330);
    if (geometryRemembered()) (void)restoreGeometry(QSettings().value(QLatin1String(kGeometry)).toByteArray());
}

void DrumEditor::rereadOwn()
{
    showAll();  // rebuilds the tracks and their Sound selection
    if (m_palette) m_palette->reread();
    if (m_kits) m_kits->reloadList();
}

void DrumEditor::setGeometryRemembered(bool on)
{
    geometryRemembered() = on;
}

void DrumEditor::rememberGeometry() const
{
    if (geometryRemembered()) QSettings().setValue(QLatin1String(kGeometry), saveGeometry());
}

void DrumEditor::hideEvent(QHideEvent* event)
{
    rememberGeometry();
    QWidget::hideEvent(event);
}

void DrumEditor::setKitSounds(const QStringList& sounds)
{
    m_kitSounds = sounds;
    if (m_kits != nullptr) m_kits->setKitSounds(sounds);
    if (basis() != nullptr) showAll();
}

bool DrumEditor::showPattern(const Loop& loop, const QString& pattern)
{
    const Pattern* target = loop.findPattern(pattern);
    if (target == nullptr || target->kind != PatternKind::Drumkit) return false;
    // a different basis: the windows beside it belonged to a track of the old one
    if (pattern != m_pattern)
    {
        m_paletteTrack = m_creatorTrack = m_recordingTrack = m_detailTrack = -1;
        m_kitMessage.clear();  // it belonged to the other pattern
    }
    m_loop = loop;
    m_pattern = pattern;
    showAll();
    return true;
}

void DrumEditor::setLoop(const Loop& loop)
{
    if (m_pattern.isEmpty()) return;
    // renamed? Then the new loop has a basis with a new name and the same content
    const QString sequence = followBase(m_loop, m_pattern, loop);
    {
        // one track fewer: the numbers after it have shifted — the windows beside it
        // (Instruments, Creator, Record sample, the panel behind "…") no longer belong to any track
        const Pattern* previous = basis();
        const Pattern* after = sequence.isEmpty() ? nullptr : loop.findPattern(sequence);
        if (previous == nullptr || after == nullptr || after->lanes.size() < previous->lanes.size())
            m_paletteTrack = m_creatorTrack = m_recordingTrack = m_detailTrack = -1;
    }
    m_loop = loop;
    if (sequence.isEmpty())
    {
        // the basis no longer exists (its last clip was deleted, another loop loaded)
        m_pattern.clear();
        close();
        return;
    }
    m_pattern = sequence;
    showAll();
}

void DrumEditor::showAll()
{
    const Pattern* target = basis();
    if (target == nullptr) return;
    setWindowTitle(tr("Drum pattern: %1").arg(m_pattern));
    m_basisName->setText(m_pattern);
    m_users->setText(tr("· used by %1 clips").arg(baseUsers(m_loop, m_pattern)));
    {
        const QSignalBlocker a(m_bars);
        m_bars->setValue(target->bars);
        const QSignalBlocker e(m_repeat);
        m_repeat->setChecked(repeatWhenLengthening());  // the other editor may have changed it
        showFx();
    }
    m_gridRow->showState(m_loop, *target);
    m_grid->setPattern(*target, m_loop.beatsPerBar, m_loop.stepsPerBeat);
    buildTracks(*target);
    fitTrackHeight();  // the grid at full height, the header rows as high as its tracks
    showKit();
    m_emptyHint->setVisible(target->lanes.empty());
    {
        DrumKit kit;
        const bool hasKit = currentKit(kit);
        const bool foreign = std::any_of(m_tracks.begin(), m_tracks.end(),
                                       [](const TrackRow& z) { return z.role->property("fehltImKit").toBool(); });
        m_foreignLine->setText(foreign && hasKit ? tr("* not in the kit %1 — the track keeps its own sound").arg(shownTitle(kit)) : QString());
        m_foreignLine->setVisible(!m_foreignLine->text().isEmpty());
    }
    selectTrack(m_grid->track());
    showSelection();
    showDetail();
    // the window Instruments selects for a track of this basis — or for none any more
    if (m_palette != nullptr)
    {
        const Track* track = trackAt(m_paletteTrack);
        if (track == nullptr) m_paletteTrack = -1;
        m_palette->setTarget(track != nullptr ? m_pattern : QString(), track != nullptr ? track->name : QString());
    }
}

const Track* DrumEditor::trackAt(int track) const
{
    const Pattern* target = basis();
    return target != nullptr && track >= 0 && track < static_cast<int>(target->lanes.size())
               ? &target->lanes[static_cast<std::size_t>(track)]
               : nullptr;
}

void DrumEditor::showSelection()
{
    const std::vector<StepPlace>& markers = m_grid->marked();
    const Pattern* target = basis();
    m_selectionLine->setVisible(target != nullptr && !target->lanes.empty());
    QString text;
    if (markers.empty())
        // otherwise nobody finds it: say how to mark
        text = tr("Shift+drag selects steps · Ctrl+click adds or removes one · a click in the bar row sets where Play "
                  "starts, Shift+click the paste marker · Ctrl+wheel zooms the time, Alt+wheel the height");
    else
    {
        std::vector<int> tracks;
        for (const StepPlace& place : markers)
            if (std::find(tracks.begin(), tracks.end(), place.lane) == tracks.end()) tracks.push_back(place.lane);
        text = tr("%1 steps in %2 tracks selected · Ctrl+C copy · Ctrl+X cut · Ctrl+V paste at the marker · Ctrl+D "
                  "duplicate · arrow keys move · Alt+Left / Right rotate · Del clears")
                   .arg(markers.size())
                   .arg(tracks.size());
    }
    if (!m_grid->message().isEmpty()) text = m_grid->message() + QStringLiteral(" · ") + text;
    m_selectionLine->setText(text);
}

QStringList DrumEditor::soundLines(int track) const
{
    const Track* target = trackAt(track);
    if (target == nullptr || track >= static_cast<int>(m_tracks.size())) return {};
    return m_tracks[static_cast<std::size_t>(track)].sound->rows();
}

void DrumEditor::fitTrackHeight()
{
    // E-Z1 a: every header row as high as its track in the grid; the grid at full
    // height, with room for the scroll bar below it
    for (TrackRow& row : m_tracks) row.series->setFixedHeight(m_grid->rowHeight());
    m_scrollArea->setFixedHeight(m_grid->sizeHint().height() + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 2);
}

void DrumEditor::buildTracks(const Pattern& pattern)
{
    if (m_tracks.size() != pattern.lanes.size())
    {
        for (TrackRow& row : m_tracks) delete row.series;
        m_tracks.clear();
        for (int s = 0; s < static_cast<int>(pattern.lanes.size()); ++s)
        {
            TrackRow row;
            row.series = new QWidget;
            row.series->setFixedHeight(m_grid->rowHeight());
            row.series->setProperty(kTrackIndex, s);
            row.series->setContextMenuPolicy(Qt::CustomContextMenu);
            row.series->installEventFilter(this);
            auto* series = new QHBoxLayout(row.series);
            series->setContentsMargins(0, 0, 0, 0);
            series->setSpacing(6);
            row.muted = new QToolButton(row.series);
            row.muted->setText(QStringLiteral("M"));
            row.muted->setCheckable(true);
            row.muted->setFixedSize(20, 20);
            row.muted->setToolTip(tr("Mute this track"));
            row.name = new QLabel(row.series);
            row.name->setFixedWidth(70);
            row.name->setProperty(kTrackIndex, s);
            row.name->installEventFilter(this);
            // the track can be moved by its name (7b a) — the cursor says so
            row.name->setCursor(Qt::OpenHandCursor);
            row.name->setToolTip(tr("Drag to move the track"));
            // the label Role (stage 21b, K1 a): a click opens the roles
            row.role = new QToolButton(row.series);
            row.role->setObjectName(QStringLiteral("drumTrackRole%1").arg(s));
            row.role->setFixedSize(kRoleWidth, 20);
            row.role->setAutoRaise(true);
            row.sound = new SoundSelection(row.series);
            row.sound->setObjectName(QStringLiteral("drumTrackSound%1").arg(s));
            row.sound->setFixedWidth(kSoundWidth);
            // "…" (stage 11c): only on a track that plays an instrument — its space stays
            // free otherwise too, so that the controls after it are aligned
            row.more = new QToolButton(row.series);
            row.more->setObjectName(QStringLiteral("drumTrackMore%1").arg(s));
            row.more->setText(QString::fromUtf8("…"));
            row.more->setFixedSize(kMoreWidth, 20);
            row.more->setToolTip(tr("Note and length of this track, play it, choose or edit its instrument"));
            {
                QSizePolicy slot = row.more->sizePolicy();
                slot.setRetainSizeWhenHidden(true);
                row.more->setSizePolicy(slot);
            }
            row.loudness = new QSlider(Qt::Horizontal, row.series);
            row.loudness->setObjectName(QStringLiteral("drumTrackVolume%1").arg(s));
            row.loudness->setRange(0, 100);
            row.loudness->setFixedWidth(48);
            row.loudness->setToolTip(tr("Volume of the track"));
            row.pan = new QSlider(Qt::Horizontal, row.series);
            row.pan->setObjectName(QStringLiteral("drumTrackPan%1").arg(s));
            row.pan->setRange(-100, 100);
            row.pan->setFixedWidth(48);
            row.pan->setToolTip(tr("Pan: left to right"));
            series->addWidget(row.muted);
            series->addWidget(row.name);
            series->addWidget(row.role);
            series->addWidget(row.sound);
            series->addWidget(row.more);
            series->addWidget(row.loudness);
            series->addWidget(row.pan);
            series->addStretch(1);
            m_trackColumn->insertWidget(1 + s, row.series);  // after the title row

            connect(row.series, &QWidget::customContextMenuRequested, this,
                    [this, s, rowWidget = row.series](QPoint place) { trackMenu(s, rowWidget->mapToGlobal(place)); });
            connect(row.muted, &QToolButton::toggled, this, [this, s](bool muted) { setMuted(s, muted); });
            connect(row.sound, &QComboBox::activated, this, [this, s, selection = row.sound](int index) {
                soundSelected(s, selection->itemData(index).toString());
            });
            connect(row.more, &QToolButton::clicked, this, [this, s] { (void)openDetail(s); });
            connect(row.role, &QToolButton::clicked, this, [this, s] { roleMenu(s); });
            // a slider reports on release — not every pixel as a step for undo
            const auto slider = [this, s](QSlider* control, bool pan) {
                const auto notify = [this, s, control, pan] {
                    if (pan)
                        setPan(s, control->value() / 100.0);
                    else
                        setLoudness(s, control->value() / 100.0);
                };
                connect(control, &QSlider::sliderReleased, this, notify);
                connect(control, &QSlider::valueChanged, this, [control, notify] {
                    if (!control->isSliderDown()) notify();
                });
            };
            slider(row.loudness, false);
            slider(row.pan, true);
            m_tracks.push_back(row);
        }
    }
    const QStringList own = ownSamples();  // read once, for all tracks
    const QStringList library = librarySounds();
    DrumKit kit;
    const bool hasKit = currentKit(kit);
    for (std::size_t s = 0; s < m_tracks.size(); ++s)
    {
        const Track& track = pattern.lanes[s];
        TrackRow& row = m_tracks[s];
        {
            // the label Role: set, guessed (in parentheses, gray) or none; if it is missing in the kit, struck through
            const std::optional<Role> role = readRole(track.role);
            const QString guessed = role ? QString() : guessRoleKind(track);
            const bool missing = role && hasKit && kit.findFor(*role) == nullptr;
            row.role->setText(role ? roleText(*role) + (missing ? QStringLiteral(" *") : QString())
                                       : guessed.isEmpty() ? QStringLiteral("—")
                                                           : QStringLiteral("(%1)").arg(guessed));
            QFont textFont = row.role->font();
            textFont.setItalic(!role);
            row.role->setFont(textFont);
            {
                // K11 a: the * and the role in the hint color, otherwise the color of the window
                QPalette colors = QWidget::palette();  // palette() refers to the window Instruments here
                if (missing) colors.setColor(QPalette::ButtonText, SignalPath::deviationColor(colors));
                row.role->setPalette(colors);
            }
            row.role->setProperty("fehltImKit", missing);
            if (missing)
                row.role->setToolTip(tr("%1 — not in the kit %2: the track keeps its sound").arg(roleText(*role), shownTitle(kit)));
            else if (role)
                row.role->setToolTip(tr("Role in the kit: a new kit gives this track the sound of %1").arg(roleText(*role)));
            else
                row.role->setToolTip(guessed.isEmpty() ? tr("No role — click to choose one. Without a role, a new kit leaves this track as it is")
                                                          : tr("Guessed: %1 — a new kit takes it. Click to choose another").arg(guessed));
        }
        const QSignalBlocker a(row.muted);
        const QSignalBlocker b(row.loudness);
        const QSignalBlocker c(row.pan);
        row.muted->setChecked(track.muted);
        row.name->setText(row.name->fontMetrics().elidedText(track.name, Qt::ElideRight, 70));
        row.name->setToolTip(track.name + QLatin1Char('\n') + tr("Drag to move the track"));
        row.sound->fill(track, m_kitSounds, own, library, true);
        // otherwise nobody finds it: say where the panel behind "…" and Edit sound... are
        if (!track.instrument.isEmpty())
            row.sound->setToolTip(row.sound->toolTip() + tr(". The button … next to it changes that"));
        else if (!track.sound.isEmpty())
            row.sound->setToolTip(row.sound->toolTip() + tr("\nRight-click the track: Edit sound... makes an instrument of it"));
        row.more->setVisible(!track.instrument.isEmpty());
        if (!row.loudness->isSliderDown()) row.loudness->setValue(static_cast<int>(std::lround(track.loudness * 100.0)));
        if (!row.pan->isSliderDown()) row.pan->setValue(static_cast<int>(std::lround(track.pan * 100.0)));
    }
}

void DrumEditor::selectTrack(int track)
{
    m_grid->setTrack(track);
    const Pattern* target = basis();
    const int selected = m_grid->track();
    for (std::size_t s = 0; s < m_tracks.size(); ++s)
    {
        QFont textFont = m_tracks[s].name->font();
        textFont.setBold(static_cast<int>(s) == selected);
        m_tracks[s].name->setFont(textFont);
    }
    m_loudnessName->setText(target != nullptr && selected >= 0 && selected < static_cast<int>(target->lanes.size())
                            ? tr("Step volume: %1").arg(target->lanes[static_cast<std::size_t>(selected)].name)
                            : QString());
}

bool DrumEditor::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress && object->property(kTrackIndex).isValid())
    {
        const int track = object->property(kTrackIndex).toInt();
        selectTrack(track);
        // by the name (7b a): the track can be dragged to another place —
        // prepared here, dragged only once the mouse moves
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton && qobject_cast<QLabel*>(object) != nullptr)
        {
            m_trackDrag = track;
            m_trackTarget = -1;
            m_trackDragStart = mouse->globalPosition().toPoint();
        }
    }
    else if (event->type() == QEvent::MouseMove && m_trackDrag >= 0 && qobject_cast<QLabel*>(object) != nullptr)
    {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if ((mouse->buttons() & Qt::LeftButton) != 0) dragTrackTo(mouse->globalPosition().toPoint());
    }
    else if (event->type() == QEvent::MouseButtonRelease && m_trackDrag >= 0 && qobject_cast<QLabel*>(object) != nullptr)
        finishTrackDrag(true);
    return QWidget::eventFilter(object, event);
}

void DrumEditor::dragTrackTo(QPoint global)
{
    if (m_trackDrag < 0 || m_tracks.empty()) return;
    if (m_trackTarget < 0 && (global - m_trackDragStart).manhattanLength() < 4) return;
    // the row under the mouse; above the first one the first, below the last one the last
    int target = static_cast<int>(m_tracks.size()) - 1;
    for (int s = 0; s < static_cast<int>(m_tracks.size()); ++s)
    {
        const QWidget* series = m_tracks[static_cast<std::size_t>(s)].series;
        const int bottom = series->mapToGlobal(QPoint(0, series->height())).y();
        if (global.y() < bottom)
        {
            target = s;
            break;
        }
    }
    m_trackTarget = target;
    for (const TrackRow& row : m_tracks) row.name->setCursor(Qt::ClosedHandCursor);
    // the dragged row highlighted, as in the ruler of the Loop panel
    if (QWidget* dragged = m_tracks[static_cast<std::size_t>(m_trackDrag)].series; !dragged->autoFillBackground())
    {
        QPalette colors = dragged->palette();
        QColor bright = colors.color(QPalette::Highlight);
        bright.setAlpha(45);
        colors.setColor(QPalette::Window, bright);
        dragged->setPalette(colors);
        dragged->setAutoFillBackground(true);
    }
    // the line: when dragged down it lands BELOW the target row, when dragged up above it
    QWidget* holder = m_tracks.front().series->parentWidget();
    if (m_trackDropLine == nullptr)
    {
        m_trackDropLine = new QWidget(holder);
        m_trackDropLine->setObjectName(QStringLiteral("drumTrackDropLine"));
        m_trackDropLine->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_trackDropLine->setAutoFillBackground(true);
        QPalette colors = m_trackDropLine->palette();
        colors.setColor(QPalette::Window, colors.color(QPalette::Highlight));
        m_trackDropLine->setPalette(colors);
    }
    const QWidget* targetRow = m_tracks[static_cast<std::size_t>(target)].series;
    const int y = target > m_trackDrag ? targetRow->geometry().bottom() : targetRow->geometry().top();
    m_trackDropLine->setGeometry(0, y - 1, holder->width(), 3);
    m_trackDropLine->setVisible(target != m_trackDrag);
    m_trackDropLine->raise();
}

void DrumEditor::finishTrackDrag(bool applyMove)
{
    const int from = m_trackDrag;
    const int to = m_trackTarget;
    if (from >= 0 && from < static_cast<int>(m_tracks.size()))
    {
        QWidget* dragged = m_tracks[static_cast<std::size_t>(from)].series;
        dragged->setAutoFillBackground(false);
        dragged->setPalette(QPalette());  // that of the window again
    }
    m_trackDrag = -1;
    m_trackTarget = -1;
    if (m_trackDropLine != nullptr) m_trackDropLine->hide();
    for (const TrackRow& row : m_tracks) row.name->setCursor(Qt::OpenHandCursor);
    if (applyMove && to >= 0 && to != from) moveTrack(from, to);
}

void DrumEditor::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && m_trackDrag >= 0)
    {
        finishTrackDrag(false);  // Esc leaves the track where it was
        return;
    }
    QWidget::keyPressEvent(event);
}

QWidget* DrumEditor::trackRow(int track) const
{
    return track >= 0 && track < static_cast<int>(m_tracks.size()) ? m_tracks[static_cast<std::size_t>(track)].series
                                                                    : nullptr;
}

void DrumEditor::moveTrack(int from, int to)
{
    Loop fresh = m_loop;
    if (!lumi::loop::moveTrack(fresh, m_pattern, from, to)) return;
    // what remembers a track follows it — the selection and the open windows
    const int selected = m_grid->track();
    const auto follows = [from, to](int& slot) {
        if (slot >= 0) slot = slotAfterMove(slot, from, to);
    };
    follows(m_paletteTrack);
    follows(m_creatorTrack);
    follows(m_convertTrack);
    follows(m_detailTrack);
    Q_EMIT edited(fresh, tr("Move track"));
    if (selected >= 0) selectTrack(slotAfterMove(selected, from, to));
}

void DrumEditor::trackMenu(int track, QPoint place)
{
    const Pattern* target = basis();
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return;
    selectTrack(track);
    QMenu menu(this);
    menu.setToolTipsVisible(true);
    {
        // Edit sound... (K1 a): what the track plays becomes an instrument
        const Track& selected = target->lanes[static_cast<std::size_t>(track)];
        QAction* sound = menu.addAction(tr("Edit sound..."), this, [this, track] { (void)editSound(track); });
        sound->setObjectName(QStringLiteral("drumTrackEditSound"));
        sound->setEnabled(!selected.isPlaying().isEmpty());
        sound->setToolTip(selected.instrument.isEmpty()
                              ? tr("Opens what this track plays as an instrument in the creator. Nothing changes until "
                                   "you save there — then the track plays your instrument")
                              : tr("Opens the instrument of this track in the creator"));
        menu.addSeparator();
    }
    menu.addAction(tr("Rename track..."), this, [this, track, name = target->lanes[static_cast<std::size_t>(track)].name] {
        bool ok = false;
        const QString fresh = lumi::ui::askText(this, tr("Rename track"), tr("Name:"), name, &ok);
        if (ok) renameTrack(track, fresh);
    });
    // 7b a: like the channels in the composer — also by dragging the name
    QAction* high = menu.addAction(tr("Move track up"), this, [this, track] { moveTrack(track, track - 1); });
    high->setObjectName(QStringLiteral("drumMoveTrackUp"));
    high->setEnabled(track > 0);
    QAction* down = menu.addAction(tr("Move track down"), this, [this, track] { moveTrack(track, track + 1); });
    down->setObjectName(QStringLiteral("drumMoveTrackDown"));
    down->setEnabled(track + 1 < static_cast<int>(target->lanes.size()));
    menu.addAction(tr("Remove track"), this, [this, track] { deleteTrack(track); });
    lumi::ui::showMenu(menu, place);
}

void DrumEditor::setHint(const QString& text)
{
    if (m_hint->text() != text) m_hint->setText(text);
}

void DrumEditor::setPlaying(bool isPlaying, double step)
{
    if (isPlaying != m_playing)
    {
        m_playing = isPlaying;
        m_play->setText(isPlaying ? tr("Stop") : tr("Play pattern"));
    }
    m_grid->setMarker(isPlaying ? step : -1.0);
    if (isPlaying) m_grid->setSecondaryMarkers({});  // our own play: only the one marker
}

void DrumEditor::showMarker(double step, lumi::ui::Axis::FollowPlayhead kind, std::vector<double> beside)
{
    m_grid->setMarker(step);
    m_grid->setSecondaryMarkers(std::move(beside));
    QScrollBar* scrollBar = m_scrollArea->horizontalScrollBar();
    if (step < 0.0 || scrollBar->isSliderDown() || scrollBar->maximum() <= 0) return;
    const int whole = static_cast<int>(step);
    const int inContent =
        m_grid->xFromStep(whole) + static_cast<int>((step - whole) * m_grid->stepWidth());
    const int target = lumi::ui::Axis::scrollForMarker(kind, inContent, m_scrollArea->viewport()->width(), scrollBar->value());
    if (target != scrollBar->value()) scrollBar->setValue(target);  // the scroll bar clamps
}

int DrumEditor::rollX() const
{
    return m_scrollArea->horizontalScrollBar()->value();
}

void DrumEditor::setPeak(double peak)
{
    const QString text = peak < 0.0 ? QStringLiteral("–") : QString::number(peak, 'f', 2);
    if (text == m_peak->text()) return;
    m_peak->setText(text);
    // above 1 the sum clips (L6 a)
    m_peak->setStyleSheet(peak > 1.0 ? QStringLiteral("color: #e05050; font-weight: bold;") : QString());
}

// --- the changes: each one reports a new version of the loop -----------------

void DrumEditor::setBars(int bars)
{
    Loop fresh = m_loop;
    if (!setPatternBars(fresh, m_pattern, bars, repeatWhenLengthening()) || fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change pattern length"));
}

void DrumEditor::setSwingOffset(double offset)
{
    Loop fresh = m_loop;
    if (!lumi::loop::setSwingOffset(fresh, m_pattern, offset)) return;
    Q_EMIT edited(fresh, tr("Change swing offset"));
}

void DrumEditor::addTrack()
{
    Loop fresh = m_loop;
    const int track = lumi::loop::addTrack(fresh, m_pattern, m_kitSounds);
    if (track < 0) return;
    Q_EMIT edited(fresh, tr("Add track"));
    selectTrack(track);
}

void DrumEditor::deleteTrack(int track)
{
    Loop fresh = m_loop;
    if (!lumi::loop::deleteTrack(fresh, m_pattern, track)) return;
    Q_EMIT edited(fresh, tr("Remove track"));
}

void DrumEditor::renameTrack(int track, const QString& name)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size()) || name.trimmed().isEmpty()) return;
    target->lanes[static_cast<std::size_t>(track)].name = name.trimmed();
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Rename track"));
}

bool DrumEditor::changeTrack(int track, const QString& what, const std::function<void(Track&)>& action)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return false;
    action(target->lanes[static_cast<std::size_t>(track)]);
    if (fresh == m_loop) return false;
    Q_EMIT edited(fresh, what);
    return true;
}

void DrumEditor::setSound(int track, const QString& sound)
{
    const bool changed = changeTrack(track, tr("Change sound"), [&sound](Track& s) {
        s.sound = sound;
        // the track plays a sound again: no instrument, Note and Length at the default
        s.instrument.clear();
        s.coreTracks.clear();
        s.height = Track().height;
        s.durationMs = kTrackDurationMs;
    });
    // nothing changed (the same sound selected again): the selection is correct again
    if (!changed) showAll();
}

// --- the sound of a track: instrument, file, recording (stage 11c, step 2) ------

void DrumEditor::soundSelected(int track, const QString& choice)
{
    if (choice == kSoundSelectionCurrent) return;  // the track already plays that
    if (choice == kSoundSelectionFile)
    {
        askForSampleFile(track);
        return;
    }
    if (choice == kSoundSelectionInstrument || choice == kSoundSelectionRecording)
    {
        // the selection shows again what the track plays — the change happens only in the window
        showAll();
        if (choice == kSoundSelectionInstrument)
            (void)openPalette(track);
        else
            (void)openRecording(track);
        return;
    }
    setSound(track, choice);
}

void DrumEditor::askForSampleFile(int track)
{
    QSettings settings;
    const QString filePath =
        QFileDialog::getOpenFileName(this, tr("Choose sample"), settings.value(QLatin1String(kSampleFolder)).toString(),
                                     tr("Audio (*.wav *.mp3 *.flac *.ogg);;All files (*)"));
    if (filePath.isEmpty())
    {
        showAll();  // the selection is back on the sound of the track
        return;
    }
    settings.setValue(QLatin1String(kSampleFolder), QFileInfo(filePath).absolutePath());
    // Decision S2 a: copy or leave in place — the same question as in the instrument creator
    const SampleCopy choice = selectSampleCopy(this, filePath, tr("Without a copy the track names the file at"),
                                               QStringLiteral("drumSampleCopyDialog"));
    if (choice == SampleCopy::Ask)
    {
        showAll();  // cancelled
        return;
    }
    if (!takeSampleFile(track, filePath, choice == SampleCopy::Copy))
    {
        QMessageBox::warning(this, tr("Sample"), tr("Could not copy %1 to My samples").arg(QDir::toNativeSeparators(filePath)));
        showAll();
    }
}

bool DrumEditor::takeSampleFile(int track, const QString& filePath, bool copy)
{
    const QString soundRef = copy ? addToOwn(filePath) : filePath;
    if (soundRef.isEmpty()) return false;
    setSound(track, soundRef);
    return true;
}

void DrumEditor::setTrackInstrument(int track, const QString& soundRef)
{
    if (soundRef.isEmpty()) return;
    const bool changed = changeTrack(track, tr("Change sound"), [&soundRef](Track& s) {
        const bool first = s.instrument.isEmpty();
        // Stage 34h-5: the articulation belongs to the instrument — a different one starts without it
        if (s.instrument != soundRef) s.coreTracks.clear();
        s.instrument = soundRef;
        if (!first) return;  // a different instrument: Note and Length stay
        // K2 a: the note by the kind of the instrument, Length 250 ms
        Instrument instrument;
        s.height = fetchInstrument(soundRef, instrument) ? InstrumentPalette::pitchForKind(instrument.kind) : Track().height;
        s.durationMs = kTrackDurationMs;
    });
    if (!changed) showAll();
}

void DrumEditor::setNote(int track, int height)
{
    (void)changeTrack(track, tr("Change note"), [height](Track& s) {
        if (!s.instrument.isEmpty()) s.height = std::clamp(height, kPitchMin, kPitchMax);
    });
}

void DrumEditor::setDuration(int track, int ms)
{
    (void)changeTrack(track, tr("Change length"), [ms](Track& s) {
        if (!s.instrument.isEmpty()) s.durationMs = std::clamp(ms, kTrackDurationMinMs, kTrackDurationMaxMs);
    });
}

bool DrumEditor::playTrack(int track)
{
    const Track* target = trackAt(track);
    if (target == nullptr || target->instrument.isEmpty()) return false;
    Q_EMIT trackToneRequested(m_pattern, track);
    return true;
}

InstrumentPalette* DrumEditor::palette() const
{
    return m_palette;
}

bool DrumEditor::openPalette(int track, bool showWindow)
{
    if (trackAt(track) == nullptr) return false;
    if (m_palette == nullptr)
    {
        m_palette = new InstrumentPalette(this);
        // Use: the instrument goes into the track the window is currently selecting for
        connect(m_palette, &InstrumentPalette::useRequested, this,
                [this](const QString& soundRef) { setTrackInstrument(m_paletteTrack, soundRef); });
        connect(m_palette, &InstrumentPalette::toneRequested, this, &DrumEditor::instrumentToneRequested);
        // Ctrl+Z / Ctrl+Y in the window: on to the panel, undo is located there
        connect(m_palette, &InstrumentPalette::undoRequested, this, &DrumEditor::undoRequested);
    }
    m_paletteTrack = track;
    const Track* target = trackAt(track);
    m_palette->setTarget(m_pattern, target->name);
    if (showWindow)
        m_palette->showInFront();
    else
        m_palette->reread();
    // the instrument of the track is selected — without auditioning it; if it does not play one yet,
    // the window is set to Drums (K3 a), the other kinds stay selectable
    if (!target->instrument.isEmpty())
        (void)m_palette->select(target->instrument);
    else
        (void)m_palette->showKind(QStringLiteral("drums"));
    return true;
}

InstrumentCreator* DrumEditor::creator() const
{
    return m_creator;
}

bool DrumEditor::openCreator(int track, bool showWindow)
{
    const Track* target = trackAt(track);
    Instrument instrument;
    if (target == nullptr || target->instrument.isEmpty() || !fetchInstrument(target->instrument, instrument)) return false;
    setUpCreator();
    m_creatorTrack = track;
    m_convertTrack = -1;  // an "Edit sound..." that was never saved no longer applies
    m_creator->setBeatMs(60000.0 / m_loop.bpm);  // "Repeat note" at the tempo of the loop
    m_creator->openInstrument(instrument);
    if (showWindow)
    {
        m_creator->show();
        m_creator->raise();
        m_creator->activateWindow();
    }
    return true;
}

void DrumEditor::setUpCreator()
{
    if (m_creator != nullptr) return;
    m_creator = new InstrumentCreator(this);
    // saved: the track now refers to what the creator has written — if it still plays an
    // instrument (with Save into the same file nothing changes in the loop). After
    // "Edit sound..." the first Save turns the track into an instrument track.
    connect(m_creator, &InstrumentCreator::saved, this, [this](const QString& soundRef) {
        const bool converting = m_convertTrack >= 0 && m_convertTrack == m_creatorTrack;
        const QString sound = m_convertSound;
        m_convertTrack = -1;
        // K2 a: the note at the Root note of the sample layer, Length as long as the recording
        int height = Track().height;
        int durationMs = kTrackDurationMs;
        if (converting)
            for (const Layer& layer : m_creator->instrument().layers)
                if (layer.oscillation == Oscillation::Sample)
                {
                    height = std::clamp(layer.rootNote, 0, 127);
                    durationMs = recordingMs(layer);
                    break;
                }
        (void)changeTrack(m_creatorTrack, converting ? tr("Edit sound") : tr("Change sound"), [&](Track& s) {
            if (!s.instrument.isEmpty())
            {
                s.instrument = soundRef;
                return;
            }
            // the track meanwhile plays something other than at "Edit sound...": it stays with that
            if (!converting || s.sound != sound) return;
            s.instrument = soundRef;
            s.height = height;
            s.durationMs = durationMs;
        });
        Q_EMIT soundsChanged();
        if (m_palette != nullptr) m_palette->reread();  // a new user instrument appears in the window right away
        showAll();  // the title may have changed even if the ref stayed
    });
    connect(m_creator, &InstrumentCreator::previewRequested, this, &DrumEditor::instrumentPreviewRequested);
    connect(m_creator, &InstrumentCreator::sampleRequested, this, &DrumEditor::sampleRequested);
    m_creator->setEngineProvider(m_engineProvider);
}

int DrumEditor::recordingMs(const Layer& layer)
{
    std::shared_ptr<const SampleData> data = sampleData(layer.sample);
    if (data == nullptr)
    {
        // only whoever has the audio engine can decode — it remembers the data while still in the signal
        Q_EMIT sampleRequested(layer.sample);
        data = sampleData(layer.sample);
    }
    if (data == nullptr || data->rate <= 0) return kTrackDurationMs;
    const double ms = 1000.0 * static_cast<double>(data->sound.frames()) / data->rate - layer.sampleStartMs;
    return std::clamp(static_cast<int>(std::ceil(ms)), kTrackDurationMinMs, kTrackDurationMaxMs);
}

Instrument DrumEditor::instrumentFromSound(const QString& sound)
{
    Instrument fresh;
    // the title from the name of the sound: "table_knock" becomes "Table knock"
    QString title = QFileInfo(sampleTitle(sound)).completeBaseName();
    title.replace(QLatin1Char('_'), QLatin1Char(' '));
    if (!title.isEmpty()) title[0] = title.at(0).toUpper();
    fresh.title = title.isEmpty() ? QStringLiteral("Sound") : title;
    fresh.kind = QStringLiteral("drums");  // K3 a
    Layer& layer = fresh.layers[0];
    layer.oscillation = Oscillation::Sample;
    layer.sample = sound;
    // at its root note, without attack and fully held, the layer plays the recording as it is
    layer.rootNote = 60;
    layer.attackMs = 0.0;
    layer.hold = 1.0;
    return fresh;
}

bool DrumEditor::editSound(int track, bool showWindow)
{
    const Track* target = trackAt(track);
    if (target == nullptr) return false;
    if (!target->instrument.isEmpty()) return openCreator(track, showWindow);  // already an instrument
    if (target->sound.isEmpty()) return false;
    setUpCreator();
    m_creatorTrack = track;
    // nothing changes in the loop — only when the creator saves
    m_convertTrack = track;
    m_convertSound = target->sound;
    m_creator->setBeatMs(60000.0 / m_loop.bpm);
    m_creator->openInstrument(instrumentFromSound(target->sound));
    if (showWindow)
    {
        m_creator->show();
        m_creator->raise();
        m_creator->activateWindow();
    }
    return true;
}

void DrumEditor::setEngineProvider(std::function<IAudioEngine*()> provider)
{
    m_engineProvider = std::move(provider);
    if (m_creator != nullptr) m_creator->setEngineProvider(m_engineProvider);
}

RecordingWindow* DrumEditor::recordingWindow() const
{
    return m_recording;
}

bool DrumEditor::openRecording(int track, bool showWindow)
{
    if (trackAt(track) == nullptr) return false;
    if (m_recording == nullptr)
    {
        m_recording = new RecordingWindow(this);
        // Save and use: the recording is the sound of the track for which the window was opened
        connect(m_recording, &RecordingWindow::saved, this, [this](const QString& soundRef) {
            if (trackAt(m_recordingTrack) == nullptr) return;
            setSound(m_recordingTrack, soundRef);
            // a different recording is now stored under a name that a track already refers to
            Q_EMIT soundsChanged();
        });
    }
    m_recordingTrack = track;
    // the engine as it is now — it may be a different one since last time
    m_recording->setEngine(m_engineProvider ? m_engineProvider() : nullptr);
    m_recording->begin();
    if (showWindow)
    {
        m_recording->show();
        m_recording->raise();
        m_recording->activateWindow();
    }
    return true;
}

bool DrumEditor::openDetail(int track, bool showWindow)
{
    const Track* target = trackAt(track);
    if (target == nullptr || target->instrument.isEmpty()) return false;
    if (m_detail == nullptr)
    {
        // a small panel below the button; a click beside it closes it
        auto* field = new QFrame(this, Qt::Popup);
        field->setObjectName(QStringLiteral("drumTrackDetail"));
        field->setFrameShape(QFrame::StyledPanel);
        auto* outer = new QVBoxLayout(field);
        m_detailTitle = new QLabel(field);
        m_detailTitle->setObjectName(QStringLiteral("drumTrackDetailTitle"));
        outer->addWidget(m_detailTitle);
        m_detailNote = new QComboBox(field);
        m_detailNote->setObjectName(QStringLiteral("drumTrackNote"));
        m_detailNote->setToolTip(tr("The pitch of every hit of this track"));
        for (int height = kPitchMin; height <= kPitchMax; ++height) m_detailNote->addItem(toneName(height), height);
        m_detailDuration = new QSpinBox(field);
        m_detailDuration->setObjectName(QStringLiteral("drumTrackLength"));
        m_detailDuration->setRange(kTrackDurationMinMs, kTrackDurationMaxMs);
        m_detailDuration->setSingleStep(10);
        m_detailDuration->setSuffix(tr(" ms"));
        m_detailDuration->setKeyboardTracking(false);
        m_detailDuration->setToolTip(tr("How long every hit is held before it fades out — the same at any tempo"));
        auto* play = new QPushButton(tr("Play"), field);
        play->setObjectName(QStringLiteral("drumTrackPlay"));
        play->setToolTip(tr("Play one hit of this track"));
        auto* values = new QHBoxLayout;
        values->addWidget(new QLabel(tr("Note"), field));
        values->addWidget(m_detailNote);
        values->addWidget(new QLabel(tr("Length"), field));
        values->addWidget(m_detailDuration);
        values->addWidget(play);
        outer->addLayout(values);
        auto* browse = new QPushButton(tr("Browse..."), field);
        browse->setObjectName(QStringLiteral("drumTrackBrowse"));
        browse->setToolTip(tr("Choose another instrument for this track"));
        auto* edit = new QPushButton(tr("Edit instrument..."), field);
        edit->setObjectName(QStringLiteral("drumTrackEditInstrument"));
        edit->setToolTip(tr("Open the instrument of this track in the creator"));
        auto* paths = new QHBoxLayout;
        paths->addWidget(browse);
        paths->addWidget(edit);
        paths->addStretch(1);
        outer->addLayout(paths);
        m_detail = field;

        connect(m_detailNote, &QComboBox::activated, this,
                [this](int index) { setNote(m_detailTrack, m_detailNote->itemData(index).toInt()); });
        connect(m_detailDuration, &QSpinBox::valueChanged, this, [this](int ms) { setDuration(m_detailTrack, ms); });
        connect(play, &QPushButton::clicked, this, [this] { (void)playTrack(m_detailTrack); });
        // the two windows come to the front: the panel gives way
        connect(browse, &QPushButton::clicked, this, [this] {
            const int trackIndex = m_detailTrack;
            m_detail->hide();
            (void)openPalette(trackIndex);
        });
        connect(edit, &QPushButton::clicked, this, [this] {
            const int trackIndex = m_detailTrack;
            m_detail->hide();
            (void)openCreator(trackIndex);
        });
    }
    m_detailTrack = track;
    showDetail();
    if (showWindow && track < static_cast<int>(m_tracks.size()))
    {
        const QToolButton* button = m_tracks[static_cast<std::size_t>(track)].more;
        m_detail->adjustSize();
        m_detail->move(button->mapToGlobal(QPoint(0, button->height())));
        m_detail->show();
    }
    return true;
}

void DrumEditor::showDetail()
{
    if (m_detail == nullptr) return;
    const Track* target = trackAt(m_detailTrack);
    if (target == nullptr || target->instrument.isEmpty())
    {
        // the track no longer exists, or it plays a sound again
        m_detailTrack = -1;
        m_detail->hide();
        return;
    }
    const QSignalBlocker a(m_detailNote);
    const QSignalBlocker b(m_detailDuration);
    m_detailTitle->setText(tr("%1 plays %2").arg(target->name, InstrumentEditor::instrumentDisplay(target->instrument)));
    int index = m_detailNote->findData(target->height);
    if (index < 0)
    {
        // a note outside `kPitchMin` … `kPitchMax` (from a file): it is shown as it is
        m_detailNote->addItem(toneName(target->height), target->height);
        index = m_detailNote->count() - 1;
    }
    m_detailNote->setCurrentIndex(index);
    m_detailDuration->setValue(target->durationMs);
}

void DrumEditor::setLoudness(int track, double loudness)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return;
    target->lanes[static_cast<std::size_t>(track)].loudness = std::clamp(loudness, 0.0, 1.0);
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change track volume"));
}

void DrumEditor::setPan(int track, double pan)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return;
    target->lanes[static_cast<std::size_t>(track)].pan = std::clamp(pan, -1.0, 1.0);
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change track pan"));
}

void DrumEditor::setMuted(int track, bool muted)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return;
    target->lanes[static_cast<std::size_t>(track)].muted = muted;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Mute track"));
}

// --- Kits (stage 21b; decisions K1 a to K5 a, S123) ---------------------------

namespace
{
/// "open hat" → "Open hat": the name of a new track from its role
QString trackNameFrom(const QString& role)
{
    return role.isEmpty() ? role : role.left(1).toUpper() + role.mid(1);
}
}  // namespace

bool DrumEditor::currentKit(DrumKit& kit) const
{
    const Pattern* target = basis();
    return target != nullptr && !target->kit.isEmpty() && fetchKit(target->kit, kit);
}

QString DrumEditor::kitText() const
{
    const Pattern* target = basis();
    if (target == nullptr || target->kit.isEmpty()) return tr("Kit");
    DrumKit kit;
    if (!fetchKit(target->kit, kit)) return tr("Kit: %1 (not found)").arg(target->kit);
    return deviates(*target, kit) ? tr("Kit: %1 (changed)").arg(shownTitle(kit)) : tr("Kit: %1").arg(shownTitle(kit));
}

void DrumEditor::showKit()
{
    m_kitButton->setText(kitText());  // the button draws the arrow of the menu itself
    // the file icon of the kits (S124, I2 a; A2 a: where a kit appears by name)
    if (m_kitButton->icon().isNull()) m_kitButton->setIcon(lumi::ui::fileKindIcon(QStringLiteral("lvkit")));
    m_kitButton->setToolTip(tr("Choose a kit: every track takes the sound of its role, the steps stay. "
                              "\"(changed)\" means a track differs from the kit"));
    m_kitLine->setText(m_kitMessage);
    m_kitLine->setVisible(!m_kitMessage.isEmpty());
}

QStringList DrumEditor::kitLines() const
{
    const Pattern* target = basis();
    const QString selected = target != nullptr ? target->kit : QString();
    QStringList rows{QStringLiteral("[Built-in kits]")};
    for (const DrumKit& kit : bundledKits()) rows << (kit.name == selected ? QStringLiteral("*") : QString()) + kit.name;
    const std::vector<DrumKit> own = ownKits();
    if (!own.empty())
    {
        rows << QStringLiteral("[My kits]");
        for (const DrumKit& kit : own) rows << (kit.name == selected ? QStringLiteral("*") : QString()) + kit.name;
    }
    const KitOptions options = kitOptions();
    rows << (options.allRoles ? QStringLiteral("[x] ") : QStringLiteral("[ ] ")) + tr("Add all roles of the kit")
           << (options.removeEmpty ? QStringLiteral("[x] ") : QStringLiteral("[ ] ")) + tr("Remove empty tracks the kit doesn't have");
    rows << tr("Save as kit...") << tr("Edit kits...");
    return rows;
}

void DrumEditor::fillKitMenu(QMenu* menu)
{
    menu->clear();
    const Pattern* target = basis();
    const QString selected = target != nullptr ? target->kit : QString();
    const auto list = [this, menu, &selected](const QString& title, const std::vector<DrumKit>& kits) {
        if (kits.empty()) return;
        menu->addSection(title);
        for (const DrumKit& kit : kits)
        {
            QAction* entry = menu->addAction(shownTitle(kit), this, [this, soundRef = kit.name] { (void)applyKit(soundRef); });
            entry->setCheckable(true);
            entry->setChecked(kit.name == selected);
            entry->setToolTip(shownDescription(kit));
        }
    };
    list(tr("Built-in kits"), bundledKits());
    list(tr("My kits"), ownKits());
    menu->addSeparator();
    // K10 a: what a kit change does with the tracks — remembered, both initially on
    const KitOptions options = kitOptions();
    QAction* all = menu->addAction(tr("Add all roles of the kit"), this, [](bool on) {
        KitOptions fresh = kitOptions();
        fresh.allRoles = on;
        setKitOptions(fresh);
    });
    all->setCheckable(true);
    all->setChecked(options.allRoles);
    all->setToolTip(tr("Choosing a kit adds a track for each of its roles that no track has, with empty steps"));
    QAction* clear = menu->addAction(tr("Remove empty tracks the kit doesn't have"), this, [](bool on) {
        KitOptions fresh = kitOptions();
        fresh.removeEmpty = on;
        setKitOptions(fresh);
    });
    clear->setCheckable(true);
    clear->setChecked(options.removeEmpty);
    clear->setToolTip(tr("Choosing a kit removes a track whose role the kit doesn't have — only if no step is set. "
                         "Tracks with steps stay and are marked with *"));
    menu->addSeparator();
    QAction* save = menu->addAction(tr("Save as kit..."), this, [this] {
        bool ok = false;
        const QString title = lumi::ui::askText(this, tr("Save as kit"), tr("Name of the kit:"), QString(), &ok);
        if (!ok || title.trimmed().isEmpty()) return;
        if (!saveAsKit(title).isEmpty()) return;
        // taken? Then ask whether to replace it
        if (!ownKitFile(ownName(title)).isEmpty() && QFileInfo::exists(ownKitFile(ownName(title))) &&
            QMessageBox::question(this, tr("Save as kit"), tr("You already have a kit named %1. Replace it?").arg(title)) ==
                QMessageBox::Yes)
            (void)saveAsKit(title, true);
    });
    save->setToolTip(tr("Saves the sounds of these tracks, by role, with volume and pan as your own kit"));
    QAction* edit = menu->addAction(tr("Edit kits..."), this, [this] { openKits(); });
    edit->setToolTip(tr("Look at the kits, make your own copy, change sounds, volume and pan"));
}

KitWindow* DrumEditor::kitWindow() const
{
    return m_kits;
}

void DrumEditor::openKits(bool showWindow)
{
    if (m_kits == nullptr)
    {
        m_kits = new KitWindow(this);
        connect(m_kits, &KitWindow::auditionRequested, this, &DrumEditor::kitAuditionRequested);
        connect(m_kits, &KitWindow::instrumentToneRequested, this, &DrumEditor::instrumentToneRequested);
        // a user kit has been rewritten or removed: button Kit and labels Role anew
        // ("(changed)" and "not in kit" depend on the kit as it is in the file now)
        connect(m_kits, &KitWindow::saved, this, [this] {
            if (basis() != nullptr) showAll();
        });
        connect(m_kits, &KitWindow::kitsChanged, this, [this] {
            if (basis() != nullptr) showAll();
        });
    }
    m_kits->setKitSounds(m_kitSounds);
    m_kits->setOpenLoop(m_loop);
    const Pattern* target = basis();
    m_kits->openFile(target != nullptr ? target->kit : QString());
    if (showWindow)
    {
        m_kits->show();
        m_kits->raise();
        m_kits->activateWindow();
    }
}

bool DrumEditor::applyKit(const QString& soundRef)
{
    DrumKit kit;
    if (!fetchKit(soundRef, kit)) return false;
    Loop fresh = m_loop;
    const Pattern* previous = basis();
    if (previous == nullptr) return false;
    const std::size_t tracksBefore = previous->lanes.size();
    const KitChange changes = lumi::loop::applyKit(fresh, m_pattern, kit, kitOptions());
    // what happened, in one line (K2 a: a track without a counterpart keeps its sound; K10 a)
    QStringList parts{tr("%1: %2 of %3 tracks took a sound from the kit")
                          .arg(shownTitle(kit))
                          .arg(changes.hit)
                          .arg(tracksBefore)};
    if (!changes.created.isEmpty())
        parts << (changes.created.size() == 1 ? tr("1 track created") : tr("%1 tracks created").arg(changes.created.size()));
    if (!changes.removed.isEmpty())
        parts << tr("empty, not in the kit, removed: %1").arg(changes.removed.join(QStringLiteral(", ")));
    if (!changes.withoutCounterpart.isEmpty())
        parts << tr("not in the kit, kept: %1").arg(changes.withoutCounterpart.join(QStringLiteral(", ")));
    if (!changes.missing.isEmpty())
        parts << tr("Add track offers: %1").arg(changes.missing.join(QStringLiteral(", ")));
    m_kitMessage = parts.join(QStringLiteral(" · "));
    if (fresh == m_loop)
    {
        showKit();  // nothing changed (the same kit once more): only the line
        return true;
    }
    Q_EMIT edited(fresh, tr("Kit: %1").arg(shownTitle(kit)));
    return true;
}

void DrumEditor::setRole(int track, const QString& role)
{
    QString text;
    if (!role.trimmed().isEmpty())
    {
        const std::optional<Role> loaded = readRole(role);
        if (!loaded) return;
        text = roleText(*loaded);
    }
    (void)changeTrack(track, tr("Change role"), [&text](Track& s) { s.role = text; });
}

void DrumEditor::roleMenu(int track)
{
    const Pattern* target = basis();
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return;
    selectTrack(track);
    // per kind the highest number a track already carries — one more is offered
    std::map<QString, int> highest;
    for (const Track& s : target->lanes)
        if (const std::optional<Role> r = readRole(s.role)) highest[r->kind] = std::max(highest[r->kind], r->number);
    const QString now = target->lanes[static_cast<std::size_t>(track)].role;
    QMenu menu(this);
    for (const QString& kind : roleKinds())
    {
        const int to = std::max(1, highest[kind] + (kind == QLatin1String("tom") || kind == QLatin1String("perc") || highest[kind] > 0 ? 1 : 0));
        for (int n = 1; n <= to; ++n)
        {
            const QString text = roleText({kind, n});
            QAction* entry = menu.addAction(text, this, [this, track, text] { setRole(track, text); });
            entry->setCheckable(true);
            entry->setChecked(text == now);
        }
    }
    menu.addSeparator();
    menu.addAction(tr("No role"), this, [this, track] { setRole(track, QString()); });
    const QWidget* label = m_tracks[static_cast<std::size_t>(track)].role;
    lumi::ui::showMenu(menu, label->mapToGlobal(QPoint(0, label->height())));
}

QStringList DrumEditor::missingRoles() const
{
    const Pattern* target = basis();
    DrumKit kit;
    if (target == nullptr || !currentKit(kit)) return {};
    Pattern probe = *target;  // guessing is only done on the trial copy
    return lumi::loop::applyKit(probe, kit).missing;
}

int DrumEditor::trackFromKit(const QString& role)
{
    DrumKit kit;
    const std::optional<Role> loaded = readRole(role);
    if (!loaded || !currentKit(kit)) return -1;
    const QString text = roleText(*loaded);
    const auto matches = std::find_if(kit.sounds.begin(), kit.sounds.end(), [&text](const KitSound& k) { return k.role == text; });
    if (matches == kit.sounds.end()) return -1;
    Loop fresh = m_loop;
    const int track = lumi::loop::addTrack(fresh, m_pattern, {});
    Pattern* target = patternIn(fresh, m_pattern);
    if (track < 0 || target == nullptr) return -1;
    Track newTrack = trackFromKitSound(*matches);
    target->lanes[static_cast<std::size_t>(track)].name.clear();  // the empty track does not count for the name
    newTrack.name = freeTrackName(*target, text);
    target->lanes[static_cast<std::size_t>(track)] = newTrack;
    Q_EMIT edited(fresh, tr("Add track"));
    selectTrack(track);
    return track;
}

void DrumEditor::newTrackClicked()
{
    const QStringList missing = missingRoles();
    if (missing.isEmpty())
    {
        addTrack();
        return;
    }
    // the roles of the kit that no track has — below them the empty track as before (K2 a)
    DrumKit kit;
    (void)currentKit(kit);
    QMenu menu(this);
    for (const QString& role : missing)
        menu.addAction(tr("%1 — from %2").arg(trackNameFrom(role), shownTitle(kit)), this, [this, role] { (void)trackFromKit(role); });
    menu.addSeparator();
    menu.addAction(tr("Empty track"), this, [this] { addTrack(); });
    lumi::ui::showMenu(menu, m_newTrack->mapToGlobal(QPoint(0, m_newTrack->height())));
}

QString DrumEditor::saveAsKit(const QString& title, bool overwrite)
{
    const Pattern* target = basis();
    const QString name = ownName(title);
    const QString file = ownKitFile(name);
    if (target == nullptr || file.isEmpty()) return {};
    if (QFileInfo::exists(file) && !overwrite) return {};
    DrumKit kit = kitFromPattern(*target, title.trimmed());
    if (!saveKit(file, kit)) return {};
    // the pattern now refers to the user kit, and its tracks carry the roles under which they were saved
    const QString soundRef = QLatin1String(kOwnPrefix) + name;
    Loop fresh = m_loop;
    Pattern* m = patternIn(fresh, m_pattern);
    guessRoles(*m);
    m->kit = soundRef;
    m_kitMessage = tr("Saved as your kit %1 (%2 roles)").arg(title.trimmed()).arg(kit.sounds.size());
    if (fresh == m_loop)
        showKit();
    else
        Q_EMIT edited(fresh, tr("Save as kit"));
    return soundRef;
}

QString DrumEditor::roleLabel(int track) const
{
    return track >= 0 && track < static_cast<int>(m_tracks.size()) ? m_tracks[static_cast<std::size_t>(track)].role->text() : QString();
}

bool DrumEditor::roleMissingInKit(int track) const
{
    return track >= 0 && track < static_cast<int>(m_tracks.size()) &&
           m_tracks[static_cast<std::size_t>(track)].role->property("fehltImKit").toBool();
}

QString DrumEditor::kitMessage() const
{
    return m_kitMessage;
}

KitOptions DrumEditor::kitOptions()
{
    QSettings settings;
    KitOptions options;
    options.allRoles = settings.value(QLatin1String(kKitAllRoles), true).toBool();
    options.removeEmpty = settings.value(QLatin1String(kKitRemoveEmpty), true).toBool();
    return options;
}

void DrumEditor::setKitOptions(const KitOptions& options)
{
    QSettings settings;
    settings.setValue(QLatin1String(kKitAllRoles), options.allRoles);
    settings.setValue(QLatin1String(kKitRemoveEmpty), options.removeEmpty);
}

QString DrumEditor::foreignLine() const
{
    return m_foreignLine->text();
}

void DrumEditor::setMarkedClip(std::optional<ClipPlace> place)
{
    m_marked = place;
    if (m_fx != nullptr) showFx();
}

std::optional<ClipPlace> DrumEditor::referenceClip() const
{
    return lumi::loop::referenceClip(m_loop, m_pattern, m_marked);
}

bool DrumEditor::setEffectsOn(bool on)
{
    const std::optional<ClipPlace> place = referenceClip();
    Loop fresh = m_loop;
    if (!place || !lumi::loop::setEffectsOn(fresh, *place, on))
    {
        showFx();  // the button is again in the state of the clip
        return false;
    }
    Q_EMIT edited(fresh, on ? tr("Effects on") : tr("Effects off"));
    return true;
}

void DrumEditor::showFx()
{
    const std::optional<ClipPlace> place = referenceClip();
    const int clip = place ? findClip(m_loop, *place) : -1;
    const LoopClip* reference = clip >= 0 ? &m_loop.channels[static_cast<std::size_t>(place->channel)].clips[static_cast<std::size_t>(clip)] : nullptr;
    const QSignalBlocker rest(m_fx);
    const bool hasEffects = reference != nullptr && reference->effects.anyOn();
    m_fx->setEnabled(hasEffects);
    m_fx->setChecked(hasEffects && reference->effectsOn);
    if (reference == nullptr)
        m_fx->setToolTip(tr("Effects: this pattern has no clip in the loop yet"));
    else if (!hasEffects)
        m_fx->setToolTip(tr("Effects of the clip %1: none — set them with Clip effects in the Loop panel").arg(clipText(m_loop, *place)));
    else
        m_fx->setToolTip(tr("Effects of the clip %1: %2 — Play pattern plays them; the same switch as in the loop. "
                            "Select another clip of this pattern in the loop to use its effects")
                             .arg(clipText(m_loop, *place), reference->effectsOn ? tr("on") : tr("off")));
}

}  // namespace lumi::loop
