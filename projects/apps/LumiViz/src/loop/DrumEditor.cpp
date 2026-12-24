/**
 * @file DrumEditor.cpp
 * @brief Loop: der Drum-Editor — das Schritt-Raster einer Basis (Stufe 6b)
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
#include "loop/Kit.hpp"  // bibliotheksKlaenge
#include "loop/GridRow.hpp"
#include "loop/Sample.hpp"
#include "loop/SamplePrompt.hpp"
#include "loop/SignalPath.hpp"  // abweichFarbe: die Hinweisfarbe
#include "UI/widgets/Achse.hpp"  // Zoom wie die Zeitachse (E-Z1 a)
#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue, frageText: in Tests abfragbar
#include "UI/widgets/PresetTypeIcons.hpp"  // dateiArtIcon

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
const char* const kGeometry = "loop/drumEditorGeometry";  ///< ein Pfad der Fensterlage: geht nie in einen Export

bool& geometryRemembered()
{
    static bool an = true;
    return an;
}

const char* const kTrackIndex = "spur";
constexpr int kSoundWidth = 124;    ///< die Auswahl „Sound" — breit genug fuer den Titel eines Instruments
constexpr int kMoreWidth = 22;      ///< der Knopf „…" einer Instrument-Spur
constexpr int kRoleWidth = 64;     ///< das Etikett Role (Stufe 21b)
constexpr int kColumnWidth = 438;  ///< die Kopfzeilen der Spuren, links vom Raster
constexpr int kBorder = 4;             ///< vor dem ersten und hinter dem letzten Schritt

}  // namespace

// =============================================================================
// SchrittRaster
// =============================================================================

StepGrid::StepGrid(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("loopSteps"));
    setFocusPolicy(Qt::StrongFocus);  // Ctrl+C, Pfeiltasten: die Tasten gelten dem Raster
}

void StepGrid::setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat)
{
    m_pattern = pattern;
    m_beats = std::max(1, beatsPerBar);
    m_perBeat = std::max(1, stepsPerBeat);
    m_drag = Drag::None;
    // die Marken bleiben, wo es ihre Schritte noch gibt (kuerzeres Muster, weniger Spuren)
    const int number = steps();
    const int trackCount = static_cast<int>(m_pattern.lanes.size());
    m_markers.erase(std::remove_if(m_markers.begin(), m_markers.end(),
                                  [number, trackCount](const StepPlace& place) {
                                      return place.lane >= trackCount || place.step >= number;
                                  }),
                   m_markers.end());
    m_insertMarker = std::clamp(m_insertMarker, 0, number);
    m_playhead = std::clamp(m_playhead, 0, std::max(0, number - 1));
    // kommt nicht die Fassung zurueck, die das Verschieben erzeugt hat, beginnt es neu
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
    if (part >= m_perBeat || rest % (stepWidth() + kStepGap) >= stepWidth()) return -1;  // eine Luecke
    const int step = strike * m_perBeat + part;
    return step < steps() ? step : -1;
}

// --- Zoom (Entscheid Patrik E-Z1 a, S135) ---------------------------------------

double StepGrid::stepExtent() const
{
    return m_stepWidth + kStepGap + static_cast<double>(kBeatGap) / std::max(1, m_perBeat);
}

void StepGrid::zoomTime(double factor, int fixedX)
{
    const double fresh = std::clamp(m_stepWidth * factor, kStepWidthMin, kStepWidthMax);
    if (fresh == m_stepWidth) return;
    // die Stelle unter xFest in Schritten (mit Bruchteil), vorher und nachher im Raster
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
    const int fresh = std::clamp(percent, kRowPercentMin, lumi::ui::Achse::kHoeheMax);
    if (fresh == m_rowPercent) return;
    m_rowPercent = fresh;
    resize(sizeHint());
    updateGeometry();
    update();
    Q_EMIT heightChanged();
}

void StepGrid::fitTo(int viewWidth)
{
    // so breit, dass alle Schritte mit Luft und Rand hineinpassen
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
        event->ignore();  // das Rad allein und Shift+Rad rollt die Flaeche, in der das Raster liegt
        return;
    }
    if (time)
        zoomTime(std::pow(lumi::ui::Achse::kZoomSchritt, notches / 120.0), static_cast<int>(event->position().x()));
    if (height)
    {
        // die Hoehe geht in ganzen Schritten: ein feines Rad sammelt, bis es eine Raste ist
        m_radRest += notches;
        const int whole = m_radRest / 120;
        m_radRest -= whole * 120;
        if (whole != 0) setRowPercent(m_rowPercent + whole * lumi::ui::Achse::kHoeheSchritt);
        lumi::ui::Achse::loeseAltVomMenue(*event);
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
    QColor an = pal.color(QPalette::Highlight);
    const int number = steps();
    const int perBar = m_beats * m_perBeat;
    const int tracks = static_cast<int>(m_pattern.lanes.size());

    // --- der Kopf: die Takte
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    p.setPen(soft);
    for (int bar = 0; bar < m_pattern.bars; ++bar)
        p.drawText(QRect(xFromStep(bar * perBar), 0, 80, kHeaderHeight), Qt::AlignLeft | Qt::AlignVCenter,
                   tr("Bar %1").arg(bar + 1));
    p.setFont(font());

    // --- die angeklickte Spur: ihre Zeile leicht hervorgehoben
    if (m_track >= 0 && m_track < tracks)
    {
        QColor row = an;
        row.setAlpha(28);
        p.fillRect(QRect(0, yFromTrack(m_track), width(), rowHeight()), row);
    }

    // --- die Schritte: jeder zweite Schlag heller; ein gesetzter Schritt so
    //     kraeftig, wie er laut ist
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
                QColor color = muted ? text : an;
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

    // --- die Marken: ein heller Rand um jeden markierten Schritt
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

    // --- die Abspielstelle (B4 b): dort beginnt Play pattern — gruen, im Kopf und als Linie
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

    // --- die Einfuegemarke: dort landet Ctrl+V
    if (tracks > 0)
    {
        const int x = xFromStep(m_insertMarker) - 2;
        QColor marker = an.lighter(150);
        p.setPen(QPen(marker, 1.4, Qt::DashLine));
        p.drawLine(x, 2, x, yFromTrack(tracks));
        p.setPen(Qt::NoPen);
        p.setBrush(marker);
        const QPoint peak[3] = {QPoint(x - 4, 1), QPoint(x + 4, 1), QPoint(x, 7)};
        p.drawPolygon(peak, 3);
    }

    // --- die Lautstaerke je Schritt der angeklickten Spur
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
            p.setBrush(an);
            p.drawRect(QRect(xFromStep(i), top + kLoudnessHeight - 1 - high, stepWidth(), high));
        }
    }

    // --- W8 a (S130): die Stellen der leiseren Clips desselben Loops im Composer, blasser
    p.setPen(QPen(QColor(255, 90, 70, 120), 2.0));
    for (const double beside : m_secondaryMarkers)
    {
        if (beside < 0.0 || beside >= number) continue;
        const int whole = static_cast<int>(beside);
        const int x = xFromStep(whole) + static_cast<int>((beside - whole) * (stepWidth() + kStepGap));
        p.drawLine(x, 0, x, height());
    }
    // --- die Abspielmarke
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
            if (value <= 0.0) value = 1.0;  // ein neuer Schritt beginnt mit voller Lautstaerke
            break;
        case Drag::Delete:
            value = 0.0;
            break;
        case Drag::Loudness:
        {
            const double height = 1.0 - static_cast<double>(place.y() - loudnessTop() - 3) / (kLoudnessHeight - 6);
            // ganz unten ist der Schritt aus
            value = height < 0.04 ? 0.0 : std::clamp(std::round(height * 100.0) / 100.0, 0.0, 1.0);
            break;
        }
        case Drag::Frame:  // markiert nur, malt nicht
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

void StepGrid::apply(const Pattern& fresh, const std::vector<StepPlace>& markers, const QString& was)
{
    const bool different = fresh.rows != m_pattern.rows;
    m_pattern = fresh;
    m_markers = markers;
    update();
    Q_EMIT selectionChanged();
    if (different) Q_EMIT changed(m_pattern, was);
}

bool StepGrid::copy()
{
    const StepCopy copy = copySteps(m_pattern, m_markers);
    if (copy.empty()) return false;
    m_copy = copy;
    m_copyTrack = startOf(m_markers).lane;
    m_message.clear();
    Q_EMIT selectionChanged();  // Paste ist jetzt moeglich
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
    // nichts still weglassen: sagen, was nicht gepasst hat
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
    // die Marke rueckt weiter: noch einmal Ctrl+V fuellt den naechsten Abschnitt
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
    // eine Folge von Tasten zaehlt vom Stand beim ersten Druck: so bleibt
    // stehen, was die Auswahl unterwegs ueberfaehrt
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
        if (!worked) return false;  // am Rand: nichts bewegt sich (V3 a)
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
        // Mit dem Haken „Right-click deletes" schaltet der Rechtsklick einen
        // gesetzten Schritt sofort aus. Sonst — und auf einem von mehreren
        // markierten oder einem leeren Schritt — oeffnet sich das Menue.
        m_rightClickDeleted = false;
        setFocus(Qt::MouseFocusReason);
        const QPoint wo = event->position().toPoint();
        if (!m_rightClickDeletes || wo.y() < kHeaderHeight || wo.y() >= loudnessTop()) return;
        const int track = (wo.y() - kHeaderHeight) / rowHeight();
        const int step = stepAt(wo.x());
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
        // die Zeile der Takte (B4 b): ein Klick setzt die Abspielstelle, Shift+Klick die Einfuegemarke
        const int number = steps();
        if (shift)
            setInsertMarker(number > 0 && place.x() >= xFromStep(number - 1) + stepWidth() ? number : stepNear(place.x()));
        else
        {
            const int step = stepNear(place.x());
            if (step == m_playhead)
                Q_EMIT playheadSelected(m_playhead);  // derselbe Schritt noch einmal: wieder dorthin springen
            else
                setPlayhead(step);
        }
        return;
    }
    const int track = (place.y() - kHeaderHeight) / rowHeight();
    if (track >= tracks)
    {
        mark({});  // ein Klick ins Leere hebt die Marken auf
        return;
    }
    if (shift)
    {
        // ein Rahmen: der ganze Bereich ist markiert, auch seine leeren Schritte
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
    if (tension == Drag::Frame) return;  // markieren aendert das Muster nicht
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
            // mit Shift dazu: nur dazulegen, was am Ziel gesetzt ist, bleibt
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
                (void)rotate(direction);  // im Kreis (Wunsch Patrik S113)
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
    // der Rechtsklick hat gerade einen Schritt geleert: kein Menue dazu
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
    // loeschen: die markierten — ohne Marken der Schritt unter der Maus
    if (anything)
        menu.addAction(tr("Clear steps"), QKeySequence(Qt::Key_Delete), this, [this] { (void)clearMarked(); });
    else
        menu.addAction(tr("Clear this step"), this, [this, here] { (void)clearStep(here); })->setEnabled(isSet);
    menu.addSeparator();
    menu.addAction(tr("Select all"), QKeySequence(Qt::CTRL | Qt::Key_A), this, [this] { markAll(); });
    lumi::ui::zeigeMenue(menu, event->globalPos());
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
    m_users->setEnabled(false);  // grau: eine Auskunft
    m_bars = new QSpinBox(this);
    m_bars->setObjectName(QStringLiteral("drumBars"));
    m_bars->setRange(kBarsMin, kBarsMax);
    m_bars->setKeyboardTracking(false);
    m_bars->setToolTip(tr("Length of the pattern in bars; its clips grow and shrink with it"));
    // B2 a (S124): laenger gestellt, wiederholen die neuen Takte die bisherigen
    m_repeat = new QCheckBox(tr("Repeat when lengthening"), this);
    m_repeat->setObjectName(QStringLiteral("drumRepeatBars"));
    m_repeat->setToolTip(tr("On: more bars repeat the bars you have — one bar becomes four of the same. Off: "
                                 "the new bars are empty"));
    m_repeat->setChecked(repeatWhenLengthening());
    connect(m_repeat, &QCheckBox::toggled, this, [](bool an) { setRepeatWhenLengthening(an); });
    m_play = new QPushButton(tr("Play pattern"), this);
    m_play->setObjectName(QStringLiteral("drumPlay"));
    m_play->setToolTip(tr("Play only this pattern, in a loop"));
    m_peak = new QLabel(QStringLiteral("–"), this);
    m_peak->setObjectName(QStringLiteral("drumPeak"));
    m_peak->setMinimumWidth(36);
    m_peak->setToolTip(tr("Peak of the mixed loop while it plays; above 1 it clips"));
    // der Knopf Kit (Stufe 21b, Skizze S123): sein Menue entsteht beim Aufklappen
    // ein Knopf mit Menue: er laesst seinem Pfeil eigenen Platz (ein QToolButton legt ihn ueber den Text)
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
    // E-Z1 a (S135): Fit — das ganze Muster in der Breite, die Spuren in Normalhoehe; der
    // Tooltip nennt die Gesten wie in der Zeitachse (ohne die mittlere Maustaste)
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("drumFit"));
    fit->setToolTip(tr("The whole pattern in width, the tracks at normal height") + QStringLiteral("\n") +
                    lumi::ui::Achse::zoomGesten().mid(0, 5).join(QLatin1Char('\n')));
    connect(fit, &QPushButton::clicked, this, [this] { m_grid->fitTo(m_scrollArea->viewport()->width()); });
    header->addWidget(fit);
    header->addSpacing(8);
    header->addWidget(new QLabel(tr("Bars"), this));
    header->addWidget(m_bars);
    header->addWidget(m_repeat);
    header->addWidget(m_play);
    // E1 a (S124): die Effekte des Bezugsclips an oder aus — derselbe Schalter wie im Loop
    m_fx = new QPushButton(QStringLiteral("FX"), this);
    m_fx->setObjectName(QStringLiteral("drumFx"));
    m_fx->setCheckable(true);
    m_fx->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("FX")) + 28);
    connect(m_fx, &QPushButton::clicked, this, [this](bool an) { (void)setEffectsOn(an); });
    header->addWidget(m_fx);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    // warum Play pattern gerade still ist (Stufe 29d, TV5 a D): wie im Instrument-Editor
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("drumHint"));
    m_hint->setEnabled(false);  // grau: eine Auskunft
    header->addSpacing(12);
    header->addWidget(m_hint);
    outer->addLayout(header);
    // was der letzte Kitwechsel getan hat (K2 a): getroffen, ohne Gegenstueck, was Add track anbietet
    m_kitLine = new QLabel(this);
    m_kitLine->setObjectName(QStringLiteral("drumKitMessage"));
    m_kitLine->setEnabled(false);
    m_kitLine->setWordWrap(true);
    m_kitLine->hide();
    outer->addWidget(m_kitLine);

    // Stufe 15a (RS1 a, SK15a-1 a): das Raster des Loops nur angezeigt — eingestellt wird es im
    // Loop-Panel —, dazu der Swing offset dieses Musters (RS1-1 a)
    m_gridRow = new GridRow(QStringLiteral("drum"), this);
    outer->addWidget(m_gridRow);

    // --- links die Kopfzeilen der Spuren, rechts das Raster; es rollt nur das Raster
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
    titleField(QString(), kMoreWidth);  // ueber dem Knopf „…"
    titleField(tr("Vol"), 48);
    titleField(tr("Pan"), 48);
    titleRow->addStretch(1);
    m_trackColumn->addWidget(title);
    // (die Zeilen der Spuren haengt `baueSpuren` hier ein)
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
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);  // lange Muster rollen, sie stauchen nicht
    m_scrollArea->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_scrollArea->setWidget(m_grid);
    body->addWidget(column, 0, Qt::AlignTop);
    body->addWidget(m_scrollArea, 1, Qt::AlignTop);
    outer->addLayout(body);
    // was das * im Etikett Role heisst (K11 a) — nur, solange eine Spur es traegt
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
    // ein Muster ohne Spuren: sagen, wie es weitergeht
    m_emptyHint = new QLabel(tr("This pattern has no tracks yet — Add track creates one."), this);
    m_emptyHint->setObjectName(QStringLiteral("drumEmptyHint"));
    m_emptyHint->setEnabled(false);
    m_emptyHint->hide();
    outer->addWidget(m_emptyHint);
    // wie man mehrere Schritte markiert — oder was markiert ist und was die Tasten tun
    m_selectionLine = new QLabel(this);
    m_selectionLine->setObjectName(QStringLiteral("drumSelection"));
    m_selectionLine->setEnabled(false);
    m_selectionLine->setWordWrap(true);
    // „Right-click deletes" (Wunsch Patrik S113): an = der Rechtsklick leert den
    // Schritt sofort; aus = er oeffnet das Menue. Die App merkt die Stellung.
    m_rightClickDeletes = new QCheckBox(tr("Right-click deletes"), this);
    m_rightClickDeletes->setObjectName(QStringLiteral("drumRightClickDeletes"));
    m_rightClickDeletes->setToolTip(tr("On: a right-click turns the step under the mouse off at once. Off: it opens the "
                                   "menu, which has an entry for that"));
    m_rightClickDeletes->setChecked(QSettings().value(QLatin1String(kRightClickDeletes), false).toBool());
    auto* selectionRow = new QHBoxLayout;
    selectionRow->addWidget(m_selectionLine, 1);
    selectionRow->addWidget(m_rightClickDeletes, 0, Qt::AlignTop);
    outer->addLayout(selectionRow);
    // was das Fenster hoeher ist als sein Inhalt, bleibt unten frei — sonst
    // verteilt das Layout die Luft zwischen Kopf, Raster-Zeile und Spuren
    outer->addStretch(1);

    connect(m_bars, &QSpinBox::valueChanged, this, [this](int bars) { setBars(bars); });
    connect(m_gridRow, &GridRow::offsetChanged, this, &DrumEditor::setSwingOffset);
    connect(m_play, &QPushButton::clicked, this, [this] { Q_EMIT playRequested(!m_playing); });
    connect(m_newTrack, &QPushButton::clicked, this, &DrumEditor::newTrackClicked);
    connect(m_grid, &StepGrid::trackSelected, this, [this](int track) { selectTrack(track); });
    connect(m_grid, &StepGrid::selectionChanged, this, &DrumEditor::showSelection);
    connect(m_grid, &StepGrid::playheadSelected, this, &DrumEditor::playheadSelected);
    // E-Z1 a: gezoomt — die Stelle unter der Maus bleibt im Fenster stehen
    connect(m_grid, &StepGrid::zoomed, this, [this](int previous, int after) {
        QScrollBar* scrollBar = m_scrollArea->horizontalScrollBar();
        scrollBar->setRange(0, std::max(0, m_grid->width() - m_scrollArea->viewport()->width()));
        scrollBar->setValue(scrollBar->value() + after - previous);
    });
    // E-Z1 a: die Spuren hoeher — die Kopfzeilen links wachsen mit
    connect(m_grid, &StepGrid::heightChanged, this, &DrumEditor::fitTrackHeight);
    m_grid->setRightClickDeletes(m_rightClickDeletes->isChecked());
    connect(m_rightClickDeletes, &QCheckBox::toggled, this, [this](bool an) {
        m_grid->setRightClickDeletes(an);
        QSettings().setValue(QLatin1String(kRightClickDeletes), an);
    });
    connect(m_grid, &StepGrid::changed, this, [this](const Pattern& fresh, const QString& was) {
        Loop version = m_loop;
        Pattern* target = patternIn(version, m_pattern);
        if (target == nullptr) return;
        target->rows = fresh.rows;
        Q_EMIT edited(version, was);
    });
    resize(944, 330);
    if (geometryRemembered()) (void)restoreGeometry(QSettings().value(QLatin1String(kGeometry)).toByteArray());
}

void DrumEditor::rereadOwn()
{
    showAll();  // baut die Spuren und ihre Auswahl Sound neu
    if (m_palette) m_palette->reread();
    if (m_kits) m_kits->reloadList();
}

void DrumEditor::setGeometryRemembered(bool an)
{
    geometryRemembered() = an;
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
    if (target == nullptr || target->art != PatternKind::Drumkit) return false;
    // eine andere Basis: die Fenster daneben galten einer Spur der alten
    if (pattern != m_pattern)
    {
        m_paletteTrack = m_creatorTrack = m_recordingTrack = m_detailTrack = -1;
        m_kitMessage.clear();  // sie galt dem anderen Muster
    }
    m_loop = loop;
    m_pattern = pattern;
    showAll();
    return true;
}

void DrumEditor::setLoop(const Loop& loop)
{
    if (m_pattern.isEmpty()) return;
    // umbenannt? Dann gibt es im neuen Loop eine Basis mit neuem Namen und demselben Inhalt
    const QString sequence = followBase(m_loop, m_pattern, loop);
    {
        // eine Spur weniger: die Nummern dahinter sind verrutscht — die Fenster daneben
        // (Instruments, Creator, Record sample, das Feld hinter „…") gelten keiner Spur mehr
        const Pattern* previous = basis();
        const Pattern* after = sequence.isEmpty() ? nullptr : loop.findPattern(sequence);
        if (previous == nullptr || after == nullptr || after->lanes.size() < previous->lanes.size())
            m_paletteTrack = m_creatorTrack = m_recordingTrack = m_detailTrack = -1;
    }
    m_loop = loop;
    if (sequence.isEmpty())
    {
        // die Basis gibt es nicht mehr (ihr letzter Clip ist geloescht, ein anderer Loop geladen)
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
        m_repeat->setChecked(repeatWhenLengthening());  // der andere Editor kann ihn umgestellt haben
        showFx();
    }
    m_gridRow->showState(m_loop, *target);
    m_grid->setPattern(*target, m_loop.beatsPerBar, m_loop.stepsPerBeat);
    buildTracks(*target);
    fitTrackHeight();  // das Raster in voller Hoehe, die Kopfzeilen so hoch wie seine Spuren
    showKit();
    m_emptyHint->setVisible(target->lanes.empty());
    {
        DrumKit kit;
        const bool hasKit = currentKit(kit);
        const bool foreign = std::any_of(m_tracks.begin(), m_tracks.end(),
                                       [](const TrackRow& z) { return z.role->property("fehltImKit").toBool(); });
        m_foreignLine->setText(foreign && hasKit ? tr("* not in the kit %1 — the track keeps its own sound").arg(kit.title) : QString());
        m_foreignLine->setVisible(!m_foreignLine->text().isEmpty());
    }
    selectTrack(m_grid->track());
    showSelection();
    showDetail();
    // das Fenster Instruments waehlt fuer eine Spur dieser Basis — oder fuer keine mehr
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
        // sonst findet es niemand: sagen, wie man markiert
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
    // E-Z1 a: jede Kopfzeile so hoch wie ihre Spur im Raster; das Raster in voller
    // Hoehe, darunter Platz fuer den Rollbalken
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
            // am Namen laesst sich die Spur verschieben (7b a) — der Zeiger sagt es
            row.name->setCursor(Qt::OpenHandCursor);
            row.name->setToolTip(tr("Drag to move the track"));
            // das Etikett Role (Stufe 21b, K1 a): ein Klick oeffnet die Rollen
            row.role = new QToolButton(row.series);
            row.role->setObjectName(QStringLiteral("drumTrackRole%1").arg(s));
            row.role->setFixedSize(kRoleWidth, 20);
            row.role->setAutoRaise(true);
            row.sound = new SoundSelection(row.series);
            row.sound->setObjectName(QStringLiteral("drumTrackSound%1").arg(s));
            row.sound->setFixedWidth(kSoundWidth);
            // „…" (Stufe 11c): nur an einer Spur, die ein Instrument spielt — sein Platz bleibt
            // auch sonst frei, damit die Regler dahinter in einer Flucht stehen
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
            m_trackColumn->insertWidget(1 + s, row.series);  // hinter der Titelzeile

            connect(row.series, &QWidget::customContextMenuRequested, this,
                    [this, s, rowWidget = row.series](QPoint place) { trackMenu(s, rowWidget->mapToGlobal(place)); });
            connect(row.muted, &QToolButton::toggled, this, [this, s](bool muted) { setMuted(s, muted); });
            connect(row.sound, &QComboBox::activated, this, [this, s, selection = row.sound](int index) {
                soundSelected(s, selection->itemData(index).toString());
            });
            connect(row.more, &QToolButton::clicked, this, [this, s] { (void)openDetail(s); });
            connect(row.role, &QToolButton::clicked, this, [this, s] { roleMenu(s); });
            // ein Schieber meldet beim Loslassen — nicht jeden Pixel als Schritt fuer Undo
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
    const QStringList own = ownSamples();  // einmal gelesen, fuer alle Spuren
    const QStringList library = librarySounds();
    DrumKit kit;
    const bool hasKit = currentKit(kit);
    for (std::size_t s = 0; s < m_tracks.size(); ++s)
    {
        const Track& track = pattern.lanes[s];
        TrackRow& row = m_tracks[s];
        {
            // das Etikett Role: gesetzt, geraten (in Klammern, grau) oder keine; fehlt sie im Kit, durchgestrichen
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
                // K11 a: das * und die Rolle in der Hinweisfarbe, sonst die Farbe des Fensters
                QPalette colors = QWidget::palette();  // palette() nennt hier das Fenster Instruments
                if (missing) colors.setColor(QPalette::ButtonText, SignalPath::deviationColor(colors));
                row.role->setPalette(colors);
            }
            row.role->setProperty("fehltImKit", missing);
            if (missing)
                row.role->setToolTip(tr("%1 — not in the kit %2: the track keeps its sound").arg(roleText(*role), kit.title));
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
        // sonst findet es niemand: sagen, wo das Feld hinter „…" und Edit sound... stehen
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
        // am Namen (7b a): die Spur laesst sich an einen anderen Platz ziehen —
        // vorbereitet hier, gezogen erst, wenn die Maus sich bewegt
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
    // die Zeile unter der Maus; ueber der ersten die erste, unter der letzten die letzte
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
    // die gezogene Zeile hervorgehoben, wie in der Achse des Panels Loop
    if (QWidget* dragged = m_tracks[static_cast<std::size_t>(m_trackDrag)].series; !dragged->autoFillBackground())
    {
        QPalette colors = dragged->palette();
        QColor bright = colors.color(QPalette::Highlight);
        bright.setAlpha(45);
        colors.setColor(QPalette::Window, bright);
        dragged->setPalette(colors);
        dragged->setAutoFillBackground(true);
    }
    // der Strich: nach unten gezogen landet sie UNTER der Zielzeile, nach oben ueber ihr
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
        dragged->setPalette(QPalette());  // wieder die des Fensters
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
        finishTrackDrag(false);  // Esc laesst die Spur, wo sie war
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
    // was sich eine Spur merkt, folgt ihr — die Auswahl und die offenen Fenster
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
        // Edit sound... (K1 a): aus dem, was die Spur spielt, wird ein Instrument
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
        const QString fresh = lumi::ui::frageText(this, tr("Rename track"), tr("Name:"), name, &ok);
        if (ok) renameTrack(track, fresh);
    });
    // 7b a: wie die Kanaele im Composer — auch durch Ziehen am Namen
    QAction* high = menu.addAction(tr("Move track up"), this, [this, track] { moveTrack(track, track - 1); });
    high->setObjectName(QStringLiteral("drumMoveTrackUp"));
    high->setEnabled(track > 0);
    QAction* down = menu.addAction(tr("Move track down"), this, [this, track] { moveTrack(track, track + 1); });
    down->setObjectName(QStringLiteral("drumMoveTrackDown"));
    down->setEnabled(track + 1 < static_cast<int>(target->lanes.size()));
    menu.addAction(tr("Remove track"), this, [this, track] { deleteTrack(track); });
    lumi::ui::zeigeMenue(menu, place);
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
    if (isPlaying) m_grid->setSecondaryMarkers({});  // eigenes Play: nur die eine Marke
}

void DrumEditor::showMarker(double step, lumi::ui::Achse::Mitlaufen art, std::vector<double> beside)
{
    m_grid->setMarker(step);
    m_grid->setSecondaryMarkers(std::move(beside));
    QScrollBar* scrollBar = m_scrollArea->horizontalScrollBar();
    if (step < 0.0 || scrollBar->isSliderDown() || scrollBar->maximum() <= 0) return;
    const int whole = static_cast<int>(step);
    const int inContent =
        m_grid->xFromStep(whole) + static_cast<int>((step - whole) * m_grid->stepWidth());
    const int target = lumi::ui::Achse::rollFuerMarke(art, inContent, m_scrollArea->viewport()->width(), scrollBar->value());
    if (target != scrollBar->value()) scrollBar->setValue(target);  // der Balken klemmt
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
    // ueber 1 uebersteuert die Summe (L6 a)
    m_peak->setStyleSheet(peak > 1.0 ? QStringLiteral("color: #e05050; font-weight: bold;") : QString());
}

// --- die Aenderungen: jede meldet eine neue Fassung des Loops ----------------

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

bool DrumEditor::changeTrack(int track, const QString& was, const std::function<void(Track&)>& tu)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || track < 0 || track >= static_cast<int>(target->lanes.size())) return false;
    tu(target->lanes[static_cast<std::size_t>(track)]);
    if (fresh == m_loop) return false;
    Q_EMIT edited(fresh, was);
    return true;
}

void DrumEditor::setSound(int track, const QString& sound)
{
    const bool changed = changeTrack(track, tr("Change sound"), [&sound](Track& s) {
        s.sound = sound;
        // die Spur spielt wieder einen Klang: kein Instrument, Note und Length auf der Vorgabe
        s.instrument.clear();
        s.coreTracks.clear();
        s.height = Track().height;
        s.durationMs = kTrackDurationMs;
    });
    // nichts geaendert (derselbe Klang noch einmal gewaehlt): die Auswahl steht wieder richtig
    if (!changed) showAll();
}

// --- der Klang einer Spur: Instrument, Datei, Aufnahme (Stufe 11c, Schritt 2) ---

void DrumEditor::soundSelected(int track, const QString& choice)
{
    if (choice == kSoundSelectionCurrent) return;  // das spielt die Spur schon
    if (choice == kSoundSelectionFile)
    {
        askForSampleFile(track);
        return;
    }
    if (choice == kSoundSelectionInstrument || choice == kSoundSelectionRecording)
    {
        // die Auswahl zeigt wieder, was die Spur spielt — geaendert wird erst im Fenster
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
        showAll();  // die Auswahl steht wieder auf dem Klang der Spur
        return;
    }
    settings.setValue(QLatin1String(kSampleFolder), QFileInfo(filePath).absolutePath());
    // Entscheid S2 a: kopieren oder am Ort lassen — dieselbe Frage wie im Instrument-Creator
    const SampleCopy choice = selectSampleCopy(this, filePath, tr("Without a copy the track names the file at"),
                                               QStringLiteral("drumSampleCopyDialog"));
    if (choice == SampleCopy::Ask)
    {
        showAll();  // abgebrochen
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
        // Stufe 34h-5: die Spielweise gehoert zum Instrument — ein anderes faengt ohne sie an
        if (s.instrument != soundRef) s.coreTracks.clear();
        s.instrument = soundRef;
        if (!first) return;  // ein anderes Instrument: Note und Length bleiben
        // K2 a: die Note nach der Art des Instruments, Length 250 ms
        Instrument instrument;
        s.height = holeInstrument(soundRef, instrument) ? InstrumentPalette::pitchForKind(instrument.art) : Track().height;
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
        // Use: das Instrument kommt in die Spur, fuer die das Fenster gerade waehlt
        connect(m_palette, &InstrumentPalette::useRequested, this,
                [this](const QString& soundRef) { setTrackInstrument(m_paletteTrack, soundRef); });
        connect(m_palette, &InstrumentPalette::toneRequested, this, &DrumEditor::instrumentToneRequested);
        // Ctrl+Z / Ctrl+Y im Fenster: weiter ans Panel, dort liegt Undo
        connect(m_palette, &InstrumentPalette::undoRequested, this, &DrumEditor::undoRequested);
    }
    m_paletteTrack = track;
    const Track* target = trackAt(track);
    m_palette->setTarget(m_pattern, target->name);
    if (showWindow)
        m_palette->showInFront();
    else
        m_palette->reread();
    // das Instrument der Spur ist gewaehlt — ohne es anzuspielen; spielt sie noch keins,
    // steht das Fenster auf Drums (K3 a), die anderen Arten bleiben waehlbar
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
    if (target == nullptr || target->instrument.isEmpty() || !holeInstrument(target->instrument, instrument)) return false;
    setUpCreator();
    m_creatorTrack = track;
    m_convertTrack = -1;  // ein „Edit sound...", das nie gespeichert wurde, gilt nicht mehr
    m_creator->setBeatMs(60000.0 / m_loop.bpm);  // „Repeat note" im Tempo des Loops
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
    // gespeichert: die Spur nennt jetzt, was der Creator geschrieben hat — wenn sie noch
    // ein Instrument spielt (bei Save in dieselbe Datei aendert sich am Loop nichts). Nach
    // „Edit sound..." macht das erste Save die Spur zur Instrument-Spur.
    connect(m_creator, &InstrumentCreator::saved, this, [this](const QString& soundRef) {
        const bool converting = m_convertTrack >= 0 && m_convertTrack == m_creatorTrack;
        const QString sound = m_convertSound;
        m_convertTrack = -1;
        // K2 a: die Note auf dem Root note der Sample-Schicht, Length so lang wie die Aufnahme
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
            // die Spur spielt inzwischen etwas anderes als beim „Edit sound...": sie bleibt dabei
            if (!converting || s.sound != sound) return;
            s.instrument = soundRef;
            s.height = height;
            s.durationMs = durationMs;
        });
        Q_EMIT soundsChanged();
        if (m_palette != nullptr) m_palette->reread();  // ein neues eigenes steht gleich im Fenster
        showAll();  // der Titel kann sich geaendert haben, auch wenn die Nennung blieb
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
        // dekodieren kann nur, wer die Audio-Engine hat — er merkt die Daten noch im Signal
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
    // der Titel aus dem Namen des Klangs: „table_knock" wird „Table knock"
    QString title = QFileInfo(sampleTitle(sound)).completeBaseName();
    title.replace(QLatin1Char('_'), QLatin1Char(' '));
    if (!title.isEmpty()) title[0] = title.at(0).toUpper();
    fresh.title = title.isEmpty() ? QStringLiteral("Sound") : title;
    fresh.art = QStringLiteral("drums");  // K3 a
    Layer& layer = fresh.layers[0];
    layer.oscillation = Oscillation::Sample;
    layer.sample = sound;
    // bei ihrem Grundton, ohne Anstieg und voll gehalten spielt die Schicht die Aufnahme, wie sie ist
    layer.rootNote = 60;
    layer.attackMs = 0.0;
    layer.hold = 1.0;
    return fresh;
}

bool DrumEditor::editSound(int track, bool showWindow)
{
    const Track* target = trackAt(track);
    if (target == nullptr) return false;
    if (!target->instrument.isEmpty()) return openCreator(track, showWindow);  // schon ein Instrument
    if (target->sound.isEmpty()) return false;
    setUpCreator();
    m_creatorTrack = track;
    // am Loop aendert sich nichts — erst wenn der Creator speichert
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
        // Save and use: die Aufnahme ist der Klang der Spur, fuer die das Fenster geoeffnet wurde
        connect(m_recording, &RecordingWindow::saved, this, [this](const QString& soundRef) {
            if (trackAt(m_recordingTrack) == nullptr) return;
            setSound(m_recordingTrack, soundRef);
            // unter einem Namen, den schon eine Spur nennt, liegt jetzt eine andere Aufnahme
            Q_EMIT soundsChanged();
        });
    }
    m_recordingTrack = track;
    // die Engine, wie sie jetzt ist — sie kann seit dem letzten Mal eine andere sein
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
        // ein kleines Feld unter dem Knopf; ein Klick daneben schliesst es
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
        // die beiden Fenster kommen nach vorn: das Feld weicht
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
        // die Spur gibt es nicht mehr, oder sie spielt wieder einen Klang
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
        // eine Note ausserhalb von `kHoeheMin` … `kHoeheMax` (aus einer Datei): sie steht da, wie sie ist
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

// --- Kits (Stufe 21b; Entscheide K1 a bis K5 a, S123) -------------------------

namespace
{
/// „open hat" → „Open hat": der Name einer neuen Spur aus ihrer Rolle
QString trackNameFrom(const QString& role)
{
    return role.isEmpty() ? role : role.left(1).toUpper() + role.mid(1);
}
}  // namespace

bool DrumEditor::currentKit(DrumKit& kit) const
{
    const Pattern* target = basis();
    return target != nullptr && !target->kit.isEmpty() && holeKit(target->kit, kit);
}

QString DrumEditor::kitText() const
{
    const Pattern* target = basis();
    if (target == nullptr || target->kit.isEmpty()) return tr("Kit");
    DrumKit kit;
    if (!holeKit(target->kit, kit)) return tr("Kit: %1 (not found)").arg(target->kit);
    return deviates(*target, kit) ? tr("Kit: %1 (changed)").arg(kit.title) : tr("Kit: %1").arg(kit.title);
}

void DrumEditor::showKit()
{
    m_kitButton->setText(kitText());  // den Pfeil des Menues zeichnet der Knopf selbst
    // das Datei-Icon der Kits (S124, I2 a; A2 a: wo ein Kit beim Namen steht)
    if (m_kitButton->icon().isNull()) m_kitButton->setIcon(lumi::ui::dateiArtIcon(QStringLiteral("lvkit")));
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
            QAction* entry = menu->addAction(kit.title, this, [this, soundRef = kit.name] { (void)applyKit(soundRef); });
            entry->setCheckable(true);
            entry->setChecked(kit.name == selected);
            entry->setToolTip(kit.description);
        }
    };
    list(tr("Built-in kits"), bundledKits());
    list(tr("My kits"), ownKits());
    menu->addSeparator();
    // K10 a: was ein Kitwechsel mit den Spuren tut — gemerkt, beide zuerst an
    const KitOptions options = kitOptions();
    QAction* all = menu->addAction(tr("Add all roles of the kit"), this, [](bool an) {
        KitOptions fresh = kitOptions();
        fresh.allRoles = an;
        setKitOptions(fresh);
    });
    all->setCheckable(true);
    all->setChecked(options.allRoles);
    all->setToolTip(tr("Choosing a kit adds a track for each of its roles that no track has, with empty steps"));
    QAction* clear = menu->addAction(tr("Remove empty tracks the kit doesn't have"), this, [](bool an) {
        KitOptions fresh = kitOptions();
        fresh.removeEmpty = an;
        setKitOptions(fresh);
    });
    clear->setCheckable(true);
    clear->setChecked(options.removeEmpty);
    clear->setToolTip(tr("Choosing a kit removes a track whose role the kit doesn't have — only if no step is set. "
                         "Tracks with steps stay and are marked with *"));
    menu->addSeparator();
    QAction* save = menu->addAction(tr("Save as kit..."), this, [this] {
        bool ok = false;
        const QString title = lumi::ui::frageText(this, tr("Save as kit"), tr("Name of the kit:"), QString(), &ok);
        if (!ok || title.trimmed().isEmpty()) return;
        if (!saveAsKit(title).isEmpty()) return;
        // vergeben? Dann fragen, ob ersetzt wird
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
        // ein eigenes Kit ist neu geschrieben oder weggefallen: Knopf Kit und Etiketten Role neu
        // („(changed)" und „not in kit" haengen am Kit, wie es jetzt in der Datei steht)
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
    if (!holeKit(soundRef, kit)) return false;
    Loop fresh = m_loop;
    const Pattern* previous = basis();
    if (previous == nullptr) return false;
    const std::size_t tracksBefore = previous->lanes.size();
    const KitChange changes = lumi::loop::applyKit(fresh, m_pattern, kit, kitOptions());
    // was geschehen ist, in einer Zeile (K2 a: wer keine Entsprechung hat, behaelt seinen Klang; K10 a)
    QStringList parts{tr("%1: %2 of %3 tracks took a sound from the kit")
                          .arg(kit.title)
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
        showKit();  // nichts geaendert (dasselbe Kit noch einmal): nur die Zeile
        return true;
    }
    Q_EMIT edited(fresh, tr("Kit: %1").arg(kit.title));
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
    // je Art die hoechste Nummer, die eine Spur schon traegt — angeboten wird eine mehr
    std::map<QString, int> highest;
    for (const Track& s : target->lanes)
        if (const std::optional<Role> r = readRole(s.role)) highest[r->art] = std::max(highest[r->art], r->number);
    const QString now = target->lanes[static_cast<std::size_t>(track)].role;
    QMenu menu(this);
    for (const QString& art : roleKinds())
    {
        const int to = std::max(1, highest[art] + (art == QLatin1String("tom") || art == QLatin1String("perc") || highest[art] > 0 ? 1 : 0));
        for (int n = 1; n <= to; ++n)
        {
            const QString text = roleText({art, n});
            QAction* entry = menu.addAction(text, this, [this, track, text] { setRole(track, text); });
            entry->setCheckable(true);
            entry->setChecked(text == now);
        }
    }
    menu.addSeparator();
    menu.addAction(tr("No role"), this, [this, track] { setRole(track, QString()); });
    const QWidget* label = m_tracks[static_cast<std::size_t>(track)].role;
    lumi::ui::zeigeMenue(menu, label->mapToGlobal(QPoint(0, label->height())));
}

QStringList DrumEditor::missingRoles() const
{
    const Pattern* target = basis();
    DrumKit kit;
    if (target == nullptr || !currentKit(kit)) return {};
    Pattern probe = *target;  // geraten wird nur auf der Probe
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
    target->lanes[static_cast<std::size_t>(track)].name.clear();  // die leere Spur zaehlt beim Namen nicht mit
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
    // die Rollen des Kits, die keine Spur hat — darunter die leere Spur wie bisher (K2 a)
    DrumKit kit;
    (void)currentKit(kit);
    QMenu menu(this);
    for (const QString& role : missing)
        menu.addAction(tr("%1 — from %2").arg(trackNameFrom(role), kit.title), this, [this, role] { (void)trackFromKit(role); });
    menu.addSeparator();
    menu.addAction(tr("Empty track"), this, [this] { addTrack(); });
    lumi::ui::zeigeMenue(menu, m_newTrack->mapToGlobal(QPoint(0, m_newTrack->height())));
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
    // das Muster nennt jetzt das eigene Kit, und seine Spuren tragen die Rollen, unter denen sie gespeichert sind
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

bool DrumEditor::setEffectsOn(bool an)
{
    const std::optional<ClipPlace> place = referenceClip();
    Loop fresh = m_loop;
    if (!place || !lumi::loop::setEffectsOn(fresh, *place, an))
    {
        showFx();  // der Knopf steht wieder, wie der Clip ist
        return false;
    }
    Q_EMIT edited(fresh, an ? tr("Effects on") : tr("Effects off"));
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
