/**
 * @file InstrumentEditorLanes.cpp
 * @brief Loop: the lanes over time in the grid of the instrument editor —
 *        pedals, Expression, Vibrato, Pitch and the switches (stage 28d;
 *        docs/audio/Spielweisen_Konzept.md §1a, SK1 a, SK2 a)
 */

#include "loop/InstrumentEditor.hpp"

#include "InstrumentModels/pluck/Pedals.hpp"  // GS-5-3: playable, suggestedPedals
#include "UI/widgets/OperationHelp.hpp"  // showMenu, executeDialog: can be queried in tests
#include "loop/PedalPlan.hpp"  // hasManuals, registerIsPlaying (S304)
#include "core/Language.hpp"

#include <QButtonGroup>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStringList>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

/// Without a pitch range at the instrument the lane shows this much (default of the *Pitch range*).
constexpr double kPitchRangeWithout = 2.0;

}  // namespace

void NoteGrid::setCarriedLanes(const std::array<bool, kControlLanes>& carries, double instrumentPitchRangeHt, double vibratoCent)
{
    if (carries == m_carries && instrumentPitchRangeHt == m_pitchRange && vibratoCent == m_vibratoDefault) return;
    m_carries = carries;
    m_pitchRange = instrumentPitchRangeHt;
    m_vibratoDefault = std::clamp(vibratoCent, 0.0, kVibratoCentMax);
    setScroll(m_rollX, m_rollY);  // the notes may have more or less height
    update();
}

namespace
{

/// Is `name` one of the seven switches of the harp pedals?
bool isPedal(const QString& name)
{
    const std::array<QString, 7>& names = NoteGrid::pedalNames();
    return std::find(names.begin(), names.end(), name) != names.end();
}

/// The setting of a pedal as a character.
QString symbolOf(int pedalPosition)
{
    return pedalPosition < 0 ? QStringLiteral("♭") : pedalPosition > 0 ? QStringLiteral("♯") : QStringLiteral("♮");
}

/// The order in the diagram (index into C D E F G A B): left D C B, right E F G A.
constexpr std::array<int, 7> kDiagramSequence = {1, 0, 6, 2, 3, 4, 5};
constexpr std::array<const char*, 7> kPedalLetters = {"C", "D", "E", "F", "G", "A", "B"};

/// 34m-10e (sketch S280): what a line of the brass means — for tooltip and hint line; empty = nothing on it.
QString lineMeaning(const QString& line, const CoreLineSpec* spec)
{
    if (line == QLatin1String("breath"))
        return NoteGrid::tr(" — the breath: strength = velocity × Expression × breath; above 1 a push of 40 · lg (Expression × "
                               "breath) dB on the velocity, at most ff");
    if (spec != nullptr && !spec->meaning.isEmpty()) return NoteGrid::tr(" — %1").arg(trTable(spec->meaning));  // 38-8
    // 37-8e (RO24 a): on a reed instrument the lip is no pitch in cents but how firmly it closes the reed
    if (line == QLatin1String("lip") && spec != nullptr && spec->unit.isEmpty())
        return NoteGrid::tr(" — the lip on the reed: loose −1 · as tuned 0 · firm +1");
    if (line == QLatin1String("lip")) return NoteGrid::tr(" — the lip against its tuned frequency; the slide does not follow");
    return {};
}

/// S304 (sketch approved, Patrik): the registers of the harpsichord in their fixed order, with names
struct RegisterName
{
    const char* lane;
    const char* name;
};
constexpr RegisterName kRegister[] = {{"eightBack", QT_TRANSLATE_NOOP("lumi::loop::NoteGrid", "8\u2032 back")},
                                      {"eightFront", QT_TRANSLATE_NOOP("lumi::loop::NoteGrid", "8\u2032 front")},
                                      {"fourFoot", QT_TRANSLATE_NOOP("lumi::loop::NoteGrid", "4\u2032")},
                                      {"coupler", QT_TRANSLATE_NOOP("lumi::loop::NoteGrid", "Coupler")},
                                      {"buffStop", QT_TRANSLATE_NOOP("lumi::loop::NoteGrid", "Buff stop")}};

}  // namespace

int NoteGrid::registerSlot(const StripLane& lane)
{
    for (std::size_t i = 0; i < std::size(kRegister); ++i)
        if (lane.switchControl == QLatin1String(kRegister[i].lane)) return static_cast<int>(i);
    return -1;
}

bool NoteGrid::hasTwoManuals() const
{
    return hasManuals(m_coreSwitches);
}

bool NoteGrid::registerOn(int slot) const
{
    return slot < 0 || registerIsPlaying(m_pattern, static_cast<std::size_t>(slot), m_coreSwitches);
}

bool NoteGrid::setManual(bool top)
{
    if (!hasTwoManuals() || m_markers.empty()) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.articulations = top ? note.articulations | kUpperManual : note.articulations & ~kUpperManual;
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, top ? tr("Upper manual") : tr("Lower manual"));
    return true;
}

void NoteGrid::addManualMenu(QMenu& menu)
{
    if (!hasTwoManuals()) return;
    QMenu* manual = menu.addMenu(tr("Manual"));
    manual->setObjectName(QStringLiteral("instrumentManualMenu"));
    manual->setEnabled(!m_markers.empty());
    for (const bool top : {false, true})
    {
        bool all = !m_markers.empty();
        for (const Note& n : m_pattern.notes)
            if (isMarked(n)) all = all && ((n.articulations & kUpperManual) != 0) == top;
        QAction* choice = manual->addAction(top ? tr("Upper") : tr("Lower"), this, [this, top] { (void)setManual(top); });
        choice->setCheckable(true);
        choice->setChecked(all);
    }
}

std::vector<NoteGrid::StripLane> NoteGrid::offeredLanes() const
{
    std::vector<StripLane> lanes;
    for (const ControlLane s : kAllControlLanes)
        if (carries(s) || !m_pattern.timeLanes.from(s).empty()) lanes.push_back({s, {}});
    // 34m-10e (sketch S280): the lines of the core, even without points, then those of the pattern the core does not know
    for (const CoreLineSpec& l : m_coreLines) lanes.push_back({ControlLane::Sustain, {}, false, l.name});
    for (const LineLane& l : m_pattern.timeLanes.lines)
    {
        const StripLane s{ControlLane::Sustain, {}, false, l.name};
        if (std::find(lanes.begin(), lanes.end(), s) == lanes.end()) lanes.push_back(s);
    }
    // GS-5-3 (GS15 a): with a pedal mechanism the seven pedals as one lane
    if (hasHarpPedals()) lanes.push_back({ControlLane::Sustain, {}, true});
    for (const SwitchLane& switchControl : m_pattern.timeLanes.switchControl)
        if (!hasHarpPedals() || !isPedal(switchControl.kind)) lanes.push_back({ControlLane::Sustain, switchControl.kind});
    // 34m-8 (sketch S271): every switch of the core, even without points (the pedals of the harp have their own row)
    for (const CoreSwitch& k : m_coreSwitches)
    {
        if (hasHarpPedals() && isPedal(k.name)) continue;
        const StripLane s{ControlLane::Sustain, k.name};
        if (std::find(lanes.begin(), lanes.end(), s) == lanes.end()) lanes.push_back(s);
    }
    // S304: the registers last, in their fixed order — even if one carries points
    std::stable_sort(lanes.begin(), lanes.end(), [](const StripLane& a, const StripLane& b) { return registerSlot(a) < registerSlot(b); });
    return lanes;
}

void NoteGrid::setCoreSwitches(std::vector<CoreSwitch> switchControl)
{
    if (m_coreSwitches == switchControl) return;
    m_coreSwitches = std::move(switchControl);
    setScroll(m_rollX, m_rollY);
    update();
}

const CoreSwitch* NoteGrid::coreSwitchOf(const QString& name) const
{
    const auto it = std::find_if(m_coreSwitches.begin(), m_coreSwitches.end(), [&](const CoreSwitch& k) { return k.name == name; });
    return it == m_coreSwitches.end() ? nullptr : &*it;
}

void NoteGrid::setCoreLines(std::vector<CoreLineSpec> lines)
{
    if (m_coreLines == lines) return;
    m_coreLines = std::move(lines);
    setScroll(m_rollX, m_rollY);
    update();
}

const CoreLineSpec* NoteGrid::coreLineOf(const QString& name) const
{
    const auto it = std::find_if(m_coreLines.begin(), m_coreLines.end(), [&](const CoreLineSpec& k) { return k.name == name; });
    return it == m_coreLines.end() ? nullptr : &*it;
}

QString NoteGrid::laneValueText(const StripLane& lane, double value) const
{
    // 34m-10e: a line of the core in its unit (cents whole, otherwise hundredths)
    if (!lane.line.isEmpty())
    {
        const CoreLineSpec* l = coreLineOf(lane.line);
        if (l != nullptr && l->unit == QLatin1String("cent"))
            return tr("%1%2 cents").arg(value > 0.0 ? QStringLiteral("+") : QString()).arg(std::lround(value));
        if (l != nullptr && !l->unit.isEmpty()) return QStringLiteral("%1%2 %3").arg(value > 0.0 ? QStringLiteral("+") : QString(), QString::number(value, 'f', 2), trTable(l->unit));
        return QString::number(value, 'f', 2);
    }
    const CoreSwitch* k = lane.switchControl.isEmpty() ? nullptr : coreSwitchOf(lane.switchControl);
    if (k == nullptr) return valueText(lane, value);
    const auto velocityLevel = static_cast<qsizetype>(std::lround(value));
    if (m_bow && lane.switchControl == QLatin1String("contact"))  // 36-8f (sketch S321)
        return velocityLevel <= 0 ? tr("Tasto") : velocityLevel == 1 ? tr("Ord.") : tr("Pont.");
    if (!k->steps.empty() && velocityLevel >= 0 && velocityLevel < k->steps.size())
    {
        QString name = k->steps[velocityLevel];
        if (!name.isEmpty()) name[0] = name[0].toUpper();
        return name;
    }
    if (k->integer) return QString::number(velocityLevel);
    return QString::number(value, 'f', 2);
}

void NoteGrid::setLaneVisible(const StripLane& lane, bool visible)
{
    if (laneVisible(lane) == visible) return;
    if (lane.pedals)
        m_pedalsVisible = visible;
    else if (!lane.line.isEmpty())
    {
        if (visible)
            m_linesVisible.push_back(lane.line);
        else
            std::erase(m_linesVisible, lane.line);
    }
    else if (lane.switchControl.isEmpty())
        m_controllerVisible[static_cast<std::size_t>(lane.controller)] = visible;
    else if (visible)
        m_switchesVisible.push_back(lane.switchControl);
    else
        m_switchesVisible.erase(std::remove(m_switchesVisible.begin(), m_switchesVisible.end(), lane.switchControl),
                                 m_switchesVisible.end());
    setScroll(m_rollX, m_rollY);
    update();
}

bool NoteGrid::laneVisible(const StripLane& lane) const
{
    if (lane.pedals) return m_pedalsVisible;
    if (!lane.line.isEmpty()) return std::find(m_linesVisible.begin(), m_linesVisible.end(), lane.line) != m_linesVisible.end();
    if (lane.switchControl.isEmpty()) return m_controllerVisible[static_cast<std::size_t>(lane.controller)];
    return std::find(m_switchesVisible.begin(), m_switchesVisible.end(), lane.switchControl) != m_switchesVisible.end();
}

void NoteGrid::showLanesWithValues()
{
    for (const ControlLane s : kAllControlLanes)
        m_controllerVisible[static_cast<std::size_t>(s)] = !m_pattern.timeLanes.from(s).empty();
    m_switchesVisible.clear();
    for (const SwitchLane& switchControl : m_pattern.timeLanes.switchControl)
        if (!switchControl.points.empty()) m_switchesVisible.push_back(switchControl.kind);
    m_linesVisible.clear();
    for (const LineLane& line : m_pattern.timeLanes.lines)
        if (!line.points.empty()) m_linesVisible.push_back(line.name);
    m_pedalsVisible = hasHarpPedals() && !pedalChanges().empty();
    setScroll(m_rollX, m_rollY);
    update();
}

std::vector<NoteGrid::StripLane> NoteGrid::visibleLanes() const
{
    std::vector<StripLane> lanes = offeredLanes();
    lanes.erase(std::remove_if(lanes.begin(), lanes.end(), [this](const StripLane& s) { return !laneVisible(s); }),
                 lanes.end());
    return lanes;
}

bool NoteGrid::hasValues(const StripLane& lane) const
{
    if (lane.pedals) return !pedalChanges().empty();
    const std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    return points != nullptr && !points->empty();
}

QString NoteGrid::laneAbbreviation(const StripLane& lane)
{
    if (lane.pedals) return tr("Pedals");
    if (!lane.line.isEmpty()) return lane.line.left(6);
    if (const int r = registerSlot(lane); r >= 0) return tr(kRegister[r].name);  // S304
    if (lane.switchControl == QLatin1String("contact") || lane.switchControl == QLatin1String("tremulant")) return lane.switchControl;  // 36-8f, 38-8: written narrower if need be
    if (!lane.switchControl.isEmpty()) return lane.switchControl.left(6);
    switch (lane.controller)
    {
        case ControlLane::Sustain: return tr("Sus");
        case ControlLane::Sostenuto: return tr("Sost");
        case ControlLane::Expression: return tr("Expr");
        case ControlLane::Vibrato: return tr("Vib");
        case ControlLane::Pitch: return tr("Pitch");
    }
    return {};
}

QString NoteGrid::laneName(const StripLane& lane)
{
    if (lane.pedals) return tr("Harp pedals");
    if (!lane.line.isEmpty()) return trTable(lane.line);
    if (const int r = registerSlot(lane); r >= 0) return tr(kRegister[r].name);  // S304
    if (!lane.switchControl.isEmpty()) return trTable(lane.switchControl);
    switch (lane.controller)
    {
        case ControlLane::Sustain: return tr("Sustain");
        case ControlLane::Sostenuto: return tr("Sostenuto");
        case ControlLane::Expression: return tr("Expression");
        case ControlLane::Vibrato: return tr("Vibrato");
        case ControlLane::Pitch: return tr("Pitch");
    }
    return {};
}

int NoteGrid::laneAt(int y) const
{
    if (y < lanesTop()) return -1;
    const int nr = (y - lanesTop()) / kLaneHeight;
    return nr < static_cast<int>(visibleLanes().size()) ? nr : -1;
}

std::pair<double, double> NoteGrid::laneRange(const StripLane& lane) const
{
    if (lane.pedals) return {-1.0, 1.0};
    // 34m-10e: the range of the core; a line the core does not know, 0 … 1
    if (!lane.line.isEmpty())
    {
        if (const CoreLineSpec* l = coreLineOf(lane.line); l != nullptr && l->to > l->from) return {l->from, l->to};
        return {0.0, 1.0};
    }
    if (!lane.switchControl.isEmpty())
    {
        // 34m-8: the range of the parameter table (with names up to the last step); a switch the core does not know, on
        // and off
        if (const CoreSwitch* k = coreSwitchOf(lane.switchControl); k != nullptr && k->to > k->from) return {k->from, k->to};
        return {0.0, 1.0};
    }
    if (lane.controller == ControlLane::Pitch)
    {
        // SK3 a: the range of the instrument — what lies beyond it is drawn truncated
        const double range = m_pitchRange > 0.0 ? m_pitchRange : kPitchRangeWithout;
        return {-range, range};
    }
    return {laneMin(lane.controller), laneMax(lane.controller)};
}

int NoteGrid::yOfValue(int nr, double value) const
{
    const std::vector<StripLane> lanes = visibleLanes();
    if (nr < 0 || nr >= static_cast<int>(lanes.size())) return -1;
    const auto [bottom, top] = laneRange(lanes[static_cast<std::size_t>(nr)]);
    const double share = std::clamp((value - bottom) / (top - bottom), 0.0, 1.0);
    // three pixels of clearance at the top and bottom
    return laneTop(nr) + kLaneHeight - 4 - static_cast<int>(std::lround(share * (kLaneHeight - 8)));
}

double NoteGrid::valueAt(int nr, int y) const
{
    const std::vector<StripLane> lanes = visibleLanes();
    if (nr < 0 || nr >= static_cast<int>(lanes.size())) return 0.0;
    const StripLane& lane = lanes[static_cast<std::size_t>(nr)];
    const auto [bottom, top] = laneRange(lane);
    const double share = std::clamp(static_cast<double>(laneTop(nr) + kLaneHeight - 4 - y) / (kLaneHeight - 8), 0.0, 1.0);
    if (!lane.line.isEmpty())
    {
        // 34m-10e: whole in cents, otherwise hundredths
        const CoreLineSpec* l = coreLineOf(lane.line);
        const double w = bottom + share * (top - bottom);
        const bool cent = l != nullptr && l->unit == QLatin1String("cent");
        return std::clamp(cent ? std::round(w) : std::round(w * 100.0) / 100.0, bottom, top);
    }
    if (!lane.switchControl.isEmpty())
    {
        const CoreSwitch* k = coreSwitchOf(lane.switchControl);
        if (k == nullptr) return share >= 0.5 ? 1.0 : 0.0;
        // 34m-8: integer values to the step, otherwise hundredths
        const double w = bottom + share * (top - bottom);
        return std::clamp(k->integer ? std::round(w) : std::round(w * 100.0) / 100.0, bottom, top);
    }
    double value = bottom + share * (top - bottom);
    // to a readable step: hundredths, Vibrato whole cents, Pitch hundredths of a semitone
    value = lane.controller == ControlLane::Vibrato ? std::round(value) : std::round(value * 100.0) / 100.0;
    return std::clamp(value, bottom, top);
}

double NoteGrid::positionAt(int x, bool free) const
{
    const double position = (x - kKeyboardWidth + m_rollX) / m_stepWidth;
    return free ? std::round(position * 100.0) / 100.0 : std::round(position);
}

namespace
{

/// The points of a lane in the pattern, for a mutable and a const pattern.
template <class M, class Lane>
auto pointsIn(M& pattern, const Lane& lane) -> decltype(&pattern.timeLanes.from(lane.controller))
{
    if (lane.pedals) return nullptr;  // GS-5-3: seven lanes, no point list of its own
    if (!lane.line.isEmpty())
    {
        for (auto& line : pattern.timeLanes.lines)
            if (line.name == lane.line) return &line.points;
        return nullptr;
    }
    if (lane.switchControl.isEmpty()) return &pattern.timeLanes.from(lane.controller);
    for (auto& switchControl : pattern.timeLanes.switchControl)
        if (switchControl.kind == lane.switchControl) return &switchControl.points;
    return nullptr;
}

/// SPT-2 (§4q): a control lane is a line with jumps (SV2 a); a switch stays a step (SPT1-1 a).
template <class Lane>
bool isLine(const Lane& lane)
{
    return !lane.pedals && lane.switchControl.isEmpty();
}

/// Does the point `i` belong to a jump (a second point at the same position before or after it)?
bool inJump(const std::vector<lumi::loop::LanePoint>& points, std::size_t i)
{
    return (i > 0 && points[i - 1].position == points[i].position) ||
           (i + 1 < points.size() && points[i + 1].position == points[i].position);
}

}  // namespace

double NoteGrid::defaultOfLane(const StripLane& lane) const
{
    // 34m-8: before the first point of a switch of the core, its value without a lane (like `switchesAtOnset`)
    if (!lane.switchControl.isEmpty())
        if (const CoreSwitch* k = coreSwitchOf(lane.switchControl)) return k->defaultValue;
    // 34m-10e: the default of the core (breath 1, lip 0)
    if (!lane.line.isEmpty())
    {
        const CoreLineSpec* l = coreLineOf(lane.line);
        return l != nullptr ? l->defaultValue : 0.0;
    }
    if (!isLine(lane)) return 0.0;
    // SV1 a: Vibrato at the depth of the layer (given by the instrument, `setCarriedLanes`)
    return lane.controller == ControlLane::Vibrato ? m_vibratoDefault : laneDefault(lane.controller);
}

int NoteGrid::jumpLineAt(int nr, QPoint place) const
{
    const std::vector<StripLane> lanes = visibleLanes();
    if (nr < 0 || nr >= static_cast<int>(lanes.size()) || !isLine(lanes[static_cast<std::size_t>(nr)])) return -1;
    const std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lanes[static_cast<std::size_t>(nr)]);
    if (points == nullptr) return -1;
    for (std::size_t i = 0; i + 1 < points->size(); ++i)
    {
        if ((*points)[i + 1].position != (*points)[i].position) continue;
        // the vertical line between the handles, without the handles themselves
        const int a = yOfValue(nr, (*points)[i].value);
        const int b = yOfValue(nr, (*points)[i + 1].value);
        const int top = std::min(a, b) + 4;
        const int bottom = std::max(a, b) - 4;
        if (std::abs(place.x() - xOfPosition((*points)[i].position)) <= 3 && place.y() >= top && place.y() <= bottom)
            return static_cast<int>(i);
    }
    return -1;
}

int NoteGrid::placeJump(const StripLane& lane, int index)
{
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (!isLine(lane) || points == nullptr || index < 0 || index >= static_cast<int>(points->size())) return -1;
    if (inJump(*points, static_cast<std::size_t>(index)) || static_cast<int>(points->size()) >= kTimeLanePointsMax) return -1;
    // two points at the same position (SV2 a); the second is the handle that is dragged afterwards
    points->insert(points->begin() + index + 1, (*points)[static_cast<std::size_t>(index)]);
    return index + 1;
}

bool NoteGrid::setJump(const StripLane& lane, int index, double value)
{
    const Pattern previous = m_pattern;
    const int second = placeJump(lane, index);
    if (second < 0) return false;
    (*pointsOf(m_pattern, lane))[static_cast<std::size_t>(second)].value = value;
    sanitizeTimeLanes(m_pattern.timeLanes, steps());
    if (m_pattern == previous) return false;
    reportLanes(tr("Add jump"));
    return true;
}

bool NoteGrid::setLaneValue(const StripLane& lane, int index, double value)
{
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (points == nullptr || index < 0 || index >= static_cast<int>(points->size())) return false;
    const Pattern previous = m_pattern;
    (*points)[static_cast<std::size_t>(index)].value = value;
    sanitizeTimeLanes(m_pattern.timeLanes, steps());
    if (m_pattern == previous) return false;
    reportLanes(tr("Change lane point"));
    return true;
}

void NoteGrid::askLaneValue(const StripLane& lane, int index)
{
    const std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (points == nullptr || index < 0 || index >= static_cast<int>(points->size())) return;
    const auto [bottom, top] = laneRange(lane);
    QInputDialog dialog(this);
    dialog.setObjectName(QStringLiteral("instrumentLaneValueDialog"));
    dialog.setWindowTitle(laneName(lane));
    dialog.setLabelText(tr("Value"));
    dialog.setInputMode(QInputDialog::DoubleInput);
    dialog.setDoubleRange(bottom, top);
    const CoreSwitch* k = lane.switchControl.isEmpty() ? nullptr : coreSwitchOf(lane.switchControl);
    const CoreLineSpec* l = lane.line.isEmpty() ? nullptr : coreLineOf(lane.line);
    const bool whole = lane.line.isEmpty() ? lane.controller == ControlLane::Vibrato || (!lane.switchControl.isEmpty() && (k == nullptr || k->integer))
                                           : l != nullptr && l->unit == QLatin1String("cent");
    dialog.setDoubleDecimals(whole ? 0 : 2);
    dialog.setDoubleValue((*points)[static_cast<std::size_t>(index)].value);
    if (lumi::ui::executeDialog(dialog) != QDialog::Accepted) return;
    (void)setLaneValue(lane, index, dialog.doubleValue());
}

QString NoteGrid::laneGesture(QPoint place) const
{
    if (QString breath = breathGesture(place); !breath.isEmpty()) return breath;  // 34m-10f-6b
    const int nr = laneAt(place.y());
    if (nr < 0 || place.y() >= tabTop() || place.x() < kKeyboardWidth) return {};
    const StripLane lane = visibleLanes()[static_cast<std::size_t>(nr)];
    if (lane.pedals) return tr("Click: set the harp pedals here");
    if (const int point = lanePointAt(nr, place); point >= 0)
    {
        if (!isLine(lane)) return tr("Drag: move the point · Double-click: type the value · Right-click: delete");
        return inJump(*pointsOf(m_pattern, lane), static_cast<std::size_t>(point))
                   ? tr("Drag up or down: value of this side of the jump · Double-click: type it · Right-click: delete")
                   : tr("Drag: move the point · Shift+click: make it a jump · Double-click: type the value · Right-click: delete");
    }
    if (jumpLineAt(nr, place) >= 0) return tr("Drag sideways: move the jump");
    return tr("Click: add a point here (Alt: off the grid) · Right-click: Clear lane") + lineMeaning(lane.line, coreLineOf(lane.line));
}

std::vector<lumi::loop::LanePoint>* NoteGrid::pointsOf(Pattern& pattern, const StripLane& lane)
{
    return pointsIn(pattern, lane);
}

const std::vector<lumi::loop::LanePoint>* NoteGrid::pointsOf(const Pattern& pattern, const StripLane& lane)
{
    return pointsIn(pattern, lane);
}

int NoteGrid::lanePointAt(int nr, QPoint place) const
{
    const std::vector<StripLane> lanes = visibleLanes();
    if (nr < 0 || nr >= static_cast<int>(lanes.size())) return -1;
    const std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lanes[static_cast<std::size_t>(nr)]);
    if (points == nullptr) return -1;
    int best = -1;
    int distance = kPointCatch + 1;
    for (int i = 0; i < static_cast<int>(points->size()); ++i)
    {
        const lumi::loop::LanePoint& p = (*points)[static_cast<std::size_t>(i)];
        const int d = std::max(std::abs(place.x() - xOfPosition(p.position)), std::abs(place.y() - yOfValue(nr, p.value)));
        if (d < distance)
        {
            distance = d;
            best = i;
        }
    }
    return best;
}

void NoteGrid::reportLanes(const QString& what)
{
    update();
    Q_EMIT changed(m_pattern, what);
}

int NoteGrid::placeLanePoint(const StripLane& lane, lumi::loop::LanePoint point)
{
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (point.position < 0.0 || point.position >= steps()) return -1;
    // 34m-10e: a line of the core — and a switch of the core (34m-8) — that the pattern does not carry yet is created by
    // the first point
    if (points == nullptr && !lane.line.isEmpty())
    {
        m_pattern.timeLanes.lines.push_back(LineLane{lane.line, {}});
        points = &m_pattern.timeLanes.lines.back().points;
    }
    else if (points == nullptr && !lane.switchControl.isEmpty() && !lane.pedals)
    {
        m_pattern.timeLanes.switchControl.push_back(SwitchLane{lane.switchControl, {}});
        points = &m_pattern.timeLanes.switchControl.back().points;
    }
    if (points == nullptr) return -1;
    // at a position with a point: it replaces it — at a jump the second one (SV2 a)
    const auto place = std::find_if(points->rbegin(), points->rend(),
                                  [&](const lumi::loop::LanePoint& p) { return p.position == point.position; });
    if (place != points->rend())
    {
        place->value = point.value;
        return static_cast<int>(std::prev(place.base()) - points->begin());
    }
    if (static_cast<int>(points->size()) >= kTimeLanePointsMax) return -1;
    const auto fresh = points->insert(std::upper_bound(points->begin(), points->end(), point,
                                                     [](const lumi::loop::LanePoint& a, const lumi::loop::LanePoint& b) {
                                                         return a.position < b.position;
                                                     }),
                                    point);
    return static_cast<int>(fresh - points->begin());
}

bool NoteGrid::setLanePoint(const StripLane& lane, lumi::loop::LanePoint point)
{
    const Pattern previous = m_pattern;
    if (placeLanePoint(lane, point) < 0) return false;
    if (m_pattern == previous) return false;
    reportLanes(tr("Add lane point"));
    return true;
}

bool NoteGrid::deleteLanePoint(const StripLane& lane, int index)
{
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (points == nullptr || index < 0 || index >= static_cast<int>(points->size())) return false;
    // at a jump only this side: the other point stays, the lane runs as a line there again
    points->erase(points->begin() + index);
    reportLanes(tr("Delete lane point"));
    return true;
}

bool NoteGrid::clearLane(const StripLane& lane)
{
    if (lane.pedals)
    {
        bool cleared = false;
        for (SwitchLane& s : m_pattern.timeLanes.switchControl)
            if (isPedal(s.kind) && !s.points.empty())
            {
                s.points.clear();
                cleared = true;
            }
        if (cleared) reportLanes(tr("Clear lane"));
        return cleared;
    }
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
    if (points == nullptr || points->empty()) return false;
    points->clear();
    reportLanes(tr("Clear lane"));
    return true;
}

QString NoteGrid::valueText(const StripLane& lane, double value)
{
    if (!lane.line.isEmpty()) return QString::number(value, 'f', 2);
    if (!lane.switchControl.isEmpty()) return value >= 0.5 ? tr("on") : tr("off");
    switch (lane.controller)
    {
        case ControlLane::Sustain:
        case ControlLane::Sostenuto:
            return tr("%1 %").arg(std::lround(value * 100.0));
        case ControlLane::Expression:
            // SK9 a: the level e², in dB 40 · lg e
            return value <= 0.0 ? tr("%1 (silent)").arg(value, 0, 'f', 2)
                               : tr("%1 (%2 dB)").arg(value, 0, 'f', 2).arg(expressionDb(value), 0, 'f', 1);
        case ControlLane::Vibrato:
            return tr("%1 cents").arg(std::lround(value));
        case ControlLane::Pitch:
            return tr("%1%2 semitones").arg(value > 0.0 ? QStringLiteral("+") : QString()).arg(value, 0, 'f', 2);
    }
    return {};
}

void NoteGrid::dragLanePoint(QPoint place, bool free)
{
    std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, m_laneDrag);
    if (points == nullptr || m_laneIndex < 0 || m_laneIndex >= static_cast<int>(points->size())) return;
    const std::vector<StripLane> lanes = visibleLanes();
    const auto nr = static_cast<int>(std::find(lanes.begin(), lanes.end(), m_laneDrag) - lanes.begin());
    if (nr >= static_cast<int>(lanes.size())) return;
    const auto i = static_cast<std::size_t>(m_laneIndex);
    // SPT-2 (§4q): a handle of a jump only vertically; the line of a jump both points horizontally; otherwise
    // a point in position and value — between its neighbours, the order stays
    const bool tick = m_drag == Drag::LaneJump && i + 1 < points->size();
    const std::size_t last = tick ? i + 1 : i;
    if (m_drag != Drag::LaneHandle)
    {
        const double before = i > 0 ? (*points)[i - 1].position : -1.0;
        const double after = last + 1 < points->size() ? (*points)[last + 1].position : static_cast<double>(steps());
        const double position = positionAt(place.x(), free);
        if (position > before && position < after && position >= 0.0)
            for (std::size_t k = i; k <= last; ++k) (*points)[k].position = position;
    }
    if (!tick) (*points)[i].value = valueAt(nr, place.y());
    update();
}

void NoteGrid::drawLanes(QPainter& p)
{
    const std::vector<StripLane> lanes = visibleLanes();
    if (lanes.empty()) return;
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor on = pal.color(QPalette::Highlight);
    // the switches coloured differently from the control lanes (sketch §1a)
    const QColor switchColor = pal.color(QPalette::Link);
    QColor soft = text;
    soft.setAlpha(130);
    QColor pale = text;
    pale.setAlpha(60);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    const int number = steps();
    const int perBar = m_beats * m_perBeat;
    const int left = kKeyboardWidth;
    const int right = std::min(width(), xFromStep(number));

    for (int nr = 0; nr < static_cast<int>(lanes.size()); ++nr)
    {
        const StripLane& lane = lanes[static_cast<std::size_t>(nr)];
        const int y0 = laneTop(nr);
        // 34m-10e: the instrument carries a line if its core knows it
        const bool carried = !lane.line.isEmpty() ? coreLineOf(lane.line) != nullptr : !lane.switchControl.isEmpty() || carries(lane.controller);
        p.setClipping(false);
        p.setPen(soft);
        p.drawLine(0, y0 + kLaneHeight - 1, width(), y0 + kLaneHeight - 1);
        p.setFont(tiny);
        p.setPen(carried ? soft : pale);
        {
            // S304: a name that is wider than the margin (8' front, Coupler) is written smaller, not cut off
            const QString abbreviation = laneAbbreviation(lane);
            const int slot = kKeyboardWidth - 4;
            const int width = QFontMetrics(tiny).horizontalAdvance(abbreviation);
            QFont narrow = tiny;
            if (width > slot) narrow.setPointSizeF(std::max(5.0, tiny.pointSizeF() * slot / (width + 1.0)));
            p.setFont(narrow);
            p.drawText(QRect(2, y0, slot, kLaneHeight), Qt::AlignLeft | Qt::AlignVCenter, abbreviation);
            p.setFont(tiny);
        }
        p.setClipRect(QRect(left, y0, viewWidth(), kLaneHeight - 1));
        // the beats faint, the bars stronger
        for (int i = 0; i <= number; i += m_perBeat)
        {
            const int x = xFromStep(i);
            if (x < left || x > width()) continue;
            QColor line = text;
            line.setAlpha(i % perBar == 0 ? 90 : 30);
            p.setPen(line);
            p.drawLine(x, y0, x, y0 + kLaneHeight - 2);
        }
        if (lane.pedals)
        {
            drawPedals(p, y0);  // GS-5-3 (GS15 a)
            continue;
        }
        const std::vector<lumi::loop::LanePoint>* points = pointsOf(m_pattern, lane);
        const bool empty = points == nullptr || points->empty();
        // Pitch: the centre line is the pitch played
        const CoreLineSpec* coreLine = lane.line.isEmpty() ? nullptr : coreLineOf(lane.line);
        if ((lane.controller == ControlLane::Pitch && isLine(lane) && lane.line.isEmpty()) ||
            (coreLine != nullptr && coreLine->from < 0.0 && coreLine->to > 0.0))  // 34m-10e: lip um 0 Cent
        {
            p.setPen(pale);
            const int null = yOfValue(nr, 0.0);
            p.drawLine(left, null, right, null);
        }
        // SV1 a, §4q: the default dashed in gray at its true height up to the first point, labelled with the value
        // 34m-8 (sketch S271): likewise for a switch of the core — before the first point its value without a lane applies
        const CoreSwitch* coreSwitch = lane.switchControl.isEmpty() ? nullptr : coreSwitchOf(lane.switchControl);
        if (isLine(lane) || empty || coreSwitch != nullptr)
        {
            const double defaultValue = defaultOfLane(lane);
            const int yDefault = yOfValue(nr, defaultValue);
            const int toX = empty ? right : xOfPosition(points->front().position);
            QPen tick(soft, 1.2);
            tick.setStyle(Qt::DashLine);
            p.setPen(tick);
            p.drawLine(std::max(left, xFromStep(0)), yDefault, toX, yDefault);
            if (empty || toX - std::max(left, xFromStep(0)) > 70)
            {
                p.setPen(soft);
                const QRect field(std::max(left, xFromStep(0)) + 4, yDefault <= y0 + kLaneHeight / 2 ? yDefault + 1 : yDefault - 14,
                                 220, 13);
                p.drawText(field, Qt::AlignLeft | Qt::AlignVCenter, tr("%1 (default)").arg(laneValueText(lane, defaultValue)));
            }
        }
        if (empty) continue;
        // 34m-10e (sketch S280): the lines of the core in their own colour
        const QColor color = !carried ? pale : !lane.line.isEmpty() ? QColor(29, 158, 117) : !lane.switchControl.isEmpty() ? switchColor : on;
        const bool steps = !isLine(lane);
        const int noiseFloor = yOfValue(nr, laneRange(lane).first);
        if (steps)
        {
            // as an area from the bottom: the value applies up to the next point, before the first one the top (off)
            QColor area = color;
            area.setAlpha(110);
            for (std::size_t i = 0; i < points->size(); ++i)
            {
                const double from = (*points)[i].position;
                const double to = i + 1 < points->size() ? (*points)[i + 1].position : static_cast<double>(number);
                const int top = yOfValue(nr, (*points)[i].value);
                // 34m-8 (sketch S271): a lane with names of the steps carries the name in every section that is wide enough
                if (coreSwitch != nullptr && !coreSwitch->steps.empty() && xOfPosition(to) - xOfPosition(from) > 50)
                {
                    p.setPen(color);
                    p.drawText(QRect(xOfPosition(from) + 4, y0 + 2, xOfPosition(to) - xOfPosition(from) - 6, 13),
                               Qt::AlignLeft | Qt::AlignVCenter, laneValueText(lane, (*points)[i].value));
                }
                if (top >= noiseFloor) continue;
                p.fillRect(QRect(QPoint(xOfPosition(from), top), QPoint(xOfPosition(to) - 1, noiseFloor)), area);
            }
        }
        else
        {
            // as a line (SV2 a): through the points — two at one position are a jump, a vertical line
            QPainterPath filePath;
            filePath.moveTo(xOfPosition(points->front().position), yOfValue(nr, points->front().value));
            for (const lumi::loop::LanePoint& point : *points) filePath.lineTo(xOfPosition(point.position), yOfValue(nr, point.value));
            p.setPen(QPen(color, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawPath(filePath);
            for (std::size_t i = 0; i + 1 < points->size(); ++i)
                if ((*points)[i + 1].position == (*points)[i].position)
                {
                    const int x = xOfPosition((*points)[i].position);
                    p.setPen(QPen(color, 2.5));
                    p.drawLine(x, yOfValue(nr, (*points)[i].value), x, yOfValue(nr, (*points)[i + 1].value));
                }
            // after the last point its value up to the end, dotted (§4q)
            QPen end(color, 1.5);
            end.setStyle(Qt::DotLine);
            p.setPen(end);
            const int yEnd = yOfValue(nr, points->back().value);
            p.drawLine(xOfPosition(points->back().position), yEnd, xFromStep(number), yEnd);
        }
        // the points; one beyond the range (Pitch, SK3 a) hollow and red — truncated, not changed
        const auto [bottom, top] = laneRange(lane);
        for (int i = 0; i < static_cast<int>(points->size()); ++i)
        {
            const lumi::loop::LanePoint& point = (*points)[static_cast<std::size_t>(i)];
            const bool truncated = point.value < bottom || point.value > top;
            const bool dragged = isLaneDrag() && m_laneDrag == lane &&
                                 (m_laneIndex == i || (m_drag == Drag::LaneJump && m_laneIndex + 1 == i));
            p.setPen(truncated ? QColor(Qt::red) : color);
            p.setBrush(truncated ? QBrush(Qt::NoBrush) : QBrush(dragged ? text : color));
            p.drawEllipse(QPoint(xOfPosition(point.position), yOfValue(nr, point.value)), 3, 3);
        }
        p.setBrush(Qt::NoBrush);
    }
    p.setClipping(false);
}

// ---------------------------------------------------------------- GS-5-3: the pedals of the harp (GS15 a)

const std::array<QString, 7>& NoteGrid::pedalNames()
{
    static const std::array<QString, 7> names = {QStringLiteral("pedalC"), QStringLiteral("pedalD"), QStringLiteral("pedalE"),
                                                 QStringLiteral("pedalF"), QStringLiteral("pedalG"), QStringLiteral("pedalA"),
                                                 QStringLiteral("pedalB")};
    return names;
}

void NoteGrid::setHarpPedals(std::optional<std::array<int, 7>> table)
{
    if (table == m_pedalTable) return;
    m_pedalTable = table;
    if (!m_pedalTable) m_pedalsVisible = false;
    setScroll(m_rollX, m_rollY);
    update();
}

std::array<int, 7> NoteGrid::pedalState(double position) const
{
    std::array<int, 7> status = m_pedalTable.value_or(std::array<int, 7>{});
    for (std::size_t i = 0; i < status.size(); ++i)
        for (const SwitchLane& s : m_pattern.timeLanes.switchControl)
            if (s.kind == pedalNames()[i] && !s.points.empty())
                status[i] = std::clamp(static_cast<int>(std::lround(levelAt(s.points, position, status[i]))), -1, 1);
    return status;
}

std::vector<double> NoteGrid::pedalChanges() const
{
    std::vector<double> positions;
    for (const SwitchLane& s : m_pattern.timeLanes.switchControl)
        if (isPedal(s.kind))
            for (const lumi::loop::LanePoint& p : s.points) positions.push_back(p.position);
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    return positions;
}

bool NoteGrid::setPedalChange(double position, const std::array<int, 7>& diagram)
{
    if (!hasHarpPedals() || position < 0.0 || position >= steps()) return false;
    const Pattern previous = m_pattern;
    for (std::size_t i = 0; i < diagram.size(); ++i)
    {
        const QString& name = pedalNames()[i];
        auto lane = std::find_if(m_pattern.timeLanes.switchControl.begin(), m_pattern.timeLanes.switchControl.end(),
                                 [&](const SwitchLane& s) { return s.kind == name; });
        if (lane == m_pattern.timeLanes.switchControl.end())
        {
            m_pattern.timeLanes.switchControl.push_back(SwitchLane{name, {}});
            lane = std::prev(m_pattern.timeLanes.switchControl.end());
        }
        std::vector<lumi::loop::LanePoint>& points = lane->points;
        // the state before: without a point at this position
        std::vector<lumi::loop::LanePoint> without;
        for (const lumi::loop::LanePoint& p : points)
            if (p.position != position) without.push_back(p);
        const int before = without.empty() ? (*m_pedalTable)[i]
                                       : static_cast<int>(std::lround(levelAt(without, std::nextafter(position, -1.0), (*m_pedalTable)[i])));
        const int value = std::clamp(diagram[i], -1, 1);
        if (value != before)
            without.insert(std::upper_bound(without.begin(), without.end(), position,
                                         [](double s, const lumi::loop::LanePoint& p) { return s < p.position; }),
                        lumi::loop::LanePoint{position, static_cast<double>(value)});
        points = std::move(without);
    }
    // a pedal without points needs no lane in the file
    std::erase_if(m_pattern.timeLanes.switchControl, [](const SwitchLane& s) { return isPedal(s.kind) && s.points.empty(); });
    sanitizeTimeLanes(m_pattern.timeLanes, steps());
    if (m_pattern == previous) return false;
    reportLanes(tr("Pedals"));
    return true;
}

bool NoteGrid::removePedalChange(double position)
{
    bool cleared = false;
    for (SwitchLane& s : m_pattern.timeLanes.switchControl)
    {
        if (!isPedal(s.kind)) continue;
        const auto path = std::remove_if(s.points.begin(), s.points.end(), [&](const lumi::loop::LanePoint& p) { return p.position == position; });
        cleared = cleared || path != s.points.end();
        s.points.erase(path, s.points.end());
    }
    std::erase_if(m_pattern.timeLanes.switchControl, [](const SwitchLane& s) { return isPedal(s.kind) && s.points.empty(); });
    if (cleared) reportLanes(tr("Remove pedal change"));
    return cleared;
}

std::array<int, 7> NoteGrid::pedalSuggestion(double position) const
{
    const std::vector<double> changes = pedalChanges();
    const auto next = std::upper_bound(changes.begin(), changes.end(), position);
    const double to = next != changes.end() ? *next : static_cast<double>(steps());
    std::vector<int> notes;
    for (const Note& n : m_pattern.notes)
        if (const double a = noteStart(n); a >= position && a < to)
            notes.push_back(n.height - ((n.articulations & kHarmonic) != 0 ? 12 : 0));
    if (notes.empty()) return pedalState(position);
    return lumi::core_models::pluck::suggestedPedals(notes);
}

bool NoteGrid::pedalPlayable(int slot) const
{
    if (!hasHarpPedals() || slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return true;
    const Note& n = m_pattern.notes[static_cast<std::size_t>(slot)];
    return lumi::core_models::pluck::playable(n.height - ((n.articulations & kHarmonic) != 0 ? 12 : 0), pedalState(noteStart(n)));
}

double NoteGrid::pedalPositionAt(int x) const
{
    for (const double s : pedalChanges())
        if (const int x0 = xOfPosition(s); x >= x0 - kPointCatch && x <= x0 + kPedalWidth) return s;
    const double position = positionAt(x, false);
    return position >= 0.0 && position < steps() ? position : -1.0;
}

void NoteGrid::drawPedals(QPainter& p, int y0)
{
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor blue = pal.color(QPalette::Highlight);
    QColor area = pal.color(QPalette::Link);
    area.setAlpha(28);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    std::vector<double> positions = pedalChanges();
    // at the start the diagram of the parameter table (or whatever applies there) if there is no change there
    if (positions.empty() || positions.front() > 0.0) positions.insert(positions.begin(), 0.0);
    std::array<int, 7> previous = m_pedalTable.value_or(std::array<int, 7>{});
    for (std::size_t n = 0; n < positions.size(); ++n)
    {
        const double position = positions[n];
        const std::array<int, 7> status = pedalState(position);
        const int x0 = xOfPosition(position);
        const QRect box(x0 + 2, y0 + 3, kPedalWidth - 4, kLaneHeight - 8);
        p.setPen(QPen(text, 0.5));
        p.setBrush(area);
        p.drawRoundedRect(box, 3, 3);
        const int center = box.center().y();
        p.drawLine(box.left() + 3, center, box.right() - 3, center);
        // per pedal a mark of 4 px at a distance of 7, the line between D C B and E F G A
        const int dividerX = box.left() + 5 + 3 * 7 + 1;
        p.drawLine(dividerX, box.top() + 3, dividerX, box.bottom() - 3);
        QStringList changed;
        for (std::size_t k = 0; k < kDiagramSequence.size(); ++k)
        {
            const auto i = static_cast<std::size_t>(kDiagramSequence[k]);
            const int x = box.left() + 5 + static_cast<int>(k) * 7 + (k >= 3 ? 5 : 0);
            // top ♭, middle ♮, bottom ♯ (like the printed diagram)
            const int y = center + status[i] * 7;
            const bool fresh = status[i] != previous[i];  // at the start against the parameter table
            p.fillRect(QRect(x, y - 3, 4, 6), fresh ? blue : text);
            if (fresh) changed << QLatin1String(kPedalLetters[i]) + symbolOf(status[i]);
        }
        // the text up to the next diagram, shortened; the tooltip has it in full
        const int to = n + 1 < positions.size() ? xOfPosition(positions[n + 1]) - 2 : box.right() + 160;
        if (const int slot = to - box.right() - 4; !changed.isEmpty() && slot >= 14)
        {
            p.setPen(blue);
            const QString row = p.fontMetrics().elidedText(changed.join(QLatin1Char(' ')), Qt::ElideRight, slot);
            p.drawText(QRect(box.right() + 4, y0, slot, kLaneHeight), Qt::AlignLeft | Qt::AlignVCenter, row);
        }
        previous = status;
    }
    p.setBrush(Qt::NoBrush);
}

void NoteGrid::askPedals(double position)
{
    if (!hasHarpPedals() || position < 0.0) return;
    QDialog prompt(this);
    prompt.setObjectName(QStringLiteral("harpPedalsDialog"));
    const int bar = m_beats * m_perBeat > 0 ? static_cast<int>(position) / (m_beats * m_perBeat) + 1 : 1;
    prompt.setWindowTitle(tr("Pedals from bar %1").arg(bar));
    auto* shape = new QVBoxLayout(&prompt);
    auto* gridValue = new QGridLayout;
    const std::array<int, 7> status = pedalState(position);
    std::array<QButtonGroup*, 7> groups{};
    const QString accidentals[3] = {QStringLiteral("♭"), QStringLiteral("♮"), QStringLiteral("♯")};
    for (int r = 0; r < 3; ++r) gridValue->addWidget(new QLabel(accidentals[r], &prompt), r + 1, 0);
    for (std::size_t k = 0; k < kDiagramSequence.size(); ++k)
    {
        const auto i = static_cast<std::size_t>(kDiagramSequence[k]);
        const int column = static_cast<int>(k) + 1 + (k >= 3 ? 1 : 0);
        gridValue->addWidget(new QLabel(QLatin1String(kPedalLetters[i]), &prompt), 0, column, Qt::AlignHCenter);
        groups[i] = new QButtonGroup(&prompt);
        for (int r = 0; r < 3; ++r)
        {
            auto* button = new QRadioButton(&prompt);
            button->setObjectName(QStringLiteral("harpPedal_%1_%2").arg(QLatin1String(kPedalLetters[i])).arg(r - 1));
            groups[i]->addButton(button, r);  // the id is the setting + 1 (Qt would assign −1 itself)
            gridValue->addWidget(button, r + 1, column, Qt::AlignHCenter);
        }
        groups[i]->button(status[i] + 1)->setChecked(true);
    }
    gridValue->setColumnMinimumWidth(4, 12);  // between D C B and E F G A
    shape->addLayout(gridValue);
    auto* row = new QHBoxLayout;
    auto* suggestion = new QPushButton(tr("Suggest from notes"), &prompt);
    suggestion->setObjectName(QStringLiteral("harpPedalsSuggest"));
    connect(suggestion, &QPushButton::clicked, &prompt, [this, position, &groups] {
        const std::array<int, 7> v = pedalSuggestion(position);
        for (std::size_t i = 0; i < v.size(); ++i) groups[i]->button(v[i] + 1)->setChecked(true);
    });
    auto* remove = new QPushButton(tr("Remove change"), &prompt);
    remove->setObjectName(QStringLiteral("harpPedalsRemove"));
    const std::vector<double> changes = pedalChanges();
    remove->setEnabled(std::find(changes.begin(), changes.end(), position) != changes.end());
    bool path = false;
    connect(remove, &QPushButton::clicked, &prompt, [&prompt, &path] {
        path = true;
        prompt.accept();
    });
    row->addWidget(suggestion);
    row->addWidget(remove);
    row->addStretch();
    shape->addLayout(row);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &prompt);
    connect(buttons, &QDialogButtonBox::accepted, &prompt, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &prompt, &QDialog::reject);
    shape->addWidget(buttons);
    if (lumi::ui::executeDialog(prompt) != QDialog::Accepted) return;
    if (path)
    {
        (void)removePedalChange(position);
        return;
    }
    std::array<int, 7> diagram{};
    for (std::size_t i = 0; i < diagram.size(); ++i) diagram[i] = groups[i]->checkedId() - 1;
    (void)setPedalChange(position, diagram);
}

bool NoteGrid::laneTooltip(const QHelpEvent& help)
{
    const QPoint place = help.pos();
    const int nr = laneAt(place.y());
    if (nr < 0 || place.y() >= tabTop()) return false;
    const StripLane lane = visibleLanes()[static_cast<std::size_t>(nr)];
    QString text;
    const bool carried = lane.pedals || (!lane.line.isEmpty() ? coreLineOf(lane.line) != nullptr : !lane.switchControl.isEmpty() || carries(lane.controller));
    if (place.x() < kKeyboardWidth)
        text = laneName(lane) + lineMeaning(lane.line, coreLineOf(lane.line));  // SK2 a: the full name above the abbreviation; 34m-10e: what
                                                         // the line means
    else if (lane.pedals)
    {
        // GS-5-3: the diagram at the position under the mouse, in words
        const double position = std::max(0.0, positionAt(place.x(), true));
        const std::array<int, 7> status = pedalState(position);
        QStringList parts;
        for (const int i : kDiagramSequence) parts << QLatin1String(kPedalLetters[static_cast<std::size_t>(i)]) + symbolOf(status[static_cast<std::size_t>(i)]);
        text = tr("%1: %2 — click to set the pedals here, right-click: Remove change, Clear lane")
                   .arg(laneName(lane), parts.join(QLatin1Char(' ')));
    }
    else if (const int point = lanePointAt(nr, place); point >= 0)
        text = tr("%1: %2 — %3")
                   .arg(laneName(lane), laneValueText(lane, (*pointsOf(m_pattern, lane))[static_cast<std::size_t>(point)].value),
                        laneGesture(place));
    else if (!hasValues(lane))
        text = tr("%1: %2 (default) — %3").arg(laneName(lane), laneValueText(lane, defaultOfLane(lane)), laneGesture(place));
    else
        text = tr("%1: %2").arg(laneName(lane), laneGesture(place));
    if (!carried) text += tr("\nThis instrument does not use it — the values stay in the pattern");
    QToolTip::showText(help.globalPos(), text, this);
    return true;
}

bool NoteGrid::laneMenu(const QContextMenuEvent& event)
{
    const QPoint place = event.pos();
    const int nr = laneAt(place.y());
    if (nr < 0 || place.y() >= tabTop() || place.x() < kKeyboardWidth) return false;
    const StripLane lane = visibleLanes()[static_cast<std::size_t>(nr)];
    if (lane.pedals)
    {
        // GS-5-3: a change removes all pedals at its position
        const double position = pedalPositionAt(place.x());
        const std::vector<double> changes = pedalChanges();
        const bool isPresent = std::find(changes.begin(), changes.end(), position) != changes.end();
        QMenu menu(this);
        menu.setObjectName(QStringLiteral("instrumentLaneMenu"));
        menu.addAction(tr("Remove change"), this, [this, position] { (void)removePedalChange(position); })->setEnabled(isPresent);
        menu.addAction(tr("Clear lane"), this, [this, lane] { (void)clearLane(lane); })->setEnabled(hasValues(lane));
        lumi::ui::showMenu(menu, event.globalPos());
        return true;
    }
    // §4q (SPT-2): a right click on a point deletes it; at a free position the menu
    if (const int point = lanePointAt(nr, place); point >= 0)
    {
        (void)deleteLanePoint(lane, point);
        return true;
    }
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("instrumentLaneMenu"));
    menu.addAction(tr("Clear lane"), this, [this, lane] { (void)clearLane(lane); })->setEnabled(hasValues(lane));
    lumi::ui::showMenu(menu, event.globalPos());
    return true;
}

// --- 34m-10f-6b (sketch AZ1-S a): the Breath marks lane ---------------------------------------------------------------

void NoteGrid::setBreathes(bool on)
{
    if (m_breathes == on) return;
    m_breathes = on;
    update();
}

int NoteGrid::breathMarkAt(QPoint place) const
{
    if (!m_breathes || place.y() < breathTop() || place.y() >= gridTop() || place.x() < kKeyboardWidth) return -1;
    int best = -1;
    int distance = kPointCatch + 1;
    const std::vector<lumi::loop::BreathMark>& breath = m_pattern.timeLanes.breath;
    for (int i = 0; i < static_cast<int>(breath.size()); ++i)
    {
        const int d = std::abs(place.x() - xOfPosition(breath[static_cast<std::size_t>(i)].position));
        if (d < distance)
        {
            distance = d;
            best = i;
        }
    }
    return best;
}

bool NoteGrid::setBreathDuration(int index, double seconds)
{
    if (index < 0 || index >= static_cast<int>(m_pattern.timeLanes.breath.size())) return false;
    return setBreathMark(index, seconds, m_pattern.timeLanes.breath[static_cast<std::size_t>(index)].amount);
}

bool NoteGrid::setBreathMark(int index, double seconds, double amount)
{
    std::vector<lumi::loop::BreathMark>& breath = m_pattern.timeLanes.breath;
    if (index < 0 || index >= static_cast<int>(breath.size())) return false;
    lumi::loop::BreathMark& a = breath[static_cast<std::size_t>(index)];
    const double duration = std::clamp(seconds, kBreathDurationMinS, kBreathDurationMaxS);
    const double share = std::clamp(amount, lumi::loop::kBreathAmountMin, 1.0);
    if (a.duration == duration && a.amount == share) return false;
    a.duration = duration;
    a.amount = share;
    reportLanes(tr("Breath mark %1 s, %2 %").arg(QString::number(duration, 'g', 3), QString::number(std::lround(share * 100.0))));
    return true;
}

bool NoteGrid::deleteBreathMark(int index)
{
    std::vector<lumi::loop::BreathMark>& breath = m_pattern.timeLanes.breath;
    if (index < 0 || index >= static_cast<int>(breath.size())) return false;
    breath.erase(breath.begin() + index);
    reportLanes(tr("Delete breath mark"));
    return true;
}

double NoteGrid::breathEndOf(int slot) const
{
    if (slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return 0.0;
    const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    const double stroke = noteStart(note);
    double end = stroke + noteDuration(note);
    const double totalSteps = steps();
    if (m_pattern.timeLanes.breath.empty() || totalSteps <= 0.0 || m_bpm <= 0.0 || m_perBeat <= 0) return end;
    // like `breathMs` in the first pass, without a tempo lane: a mark at the start of the pattern applies at the end of
    // the pass
    const double stepsPerS = m_bpm / 60.0 * m_perBeat;
    const double minSteps = kBreathNoteMinMs / 1000.0 * stepsPerS;
    for (int r = 0; r <= 1; ++r)
        for (const lumi::loop::BreathMark& a : m_pattern.timeLanes.breath)
        {
            const double position = r * totalSteps + a.position;
            if (position <= stroke) continue;
            const double beforeBreath = position - a.duration * stepsPerS;
            if (end > beforeBreath) end = std::min(end, std::max(stroke + minSteps, beforeBreath));
        }
    return end;
}

QString NoteGrid::breathGesture(QPoint place) const
{
    if (!m_breathes || place.y() < breathTop() || place.y() >= gridTop() || place.x() < kKeyboardWidth) return {};
    if (breathMarkAt(place) >= 0)
        return tr("Drag: move the breath mark · Double-click: how long the breath takes and how much · Right-click: delete");
    return tr("Click: add a breath mark here (Alt: off the grid) — the note before it ends that much earlier");
}

void NoteGrid::askBreathDuration(int index)
{
    if (index < 0 || index >= static_cast<int>(m_pattern.timeLanes.breath.size())) return;
    const lumi::loop::BreathMark& a = m_pattern.timeLanes.breath[static_cast<std::size_t>(index)];
    // 34m-10f-8 (EA1 a): duration and amount in one dialog
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("instrumentBreathDialog"));
    dialog.setWindowTitle(tr("Breath mark"));
    auto* gridValue = new QGridLayout(&dialog);
    auto* duration = new QDoubleSpinBox(&dialog);
    duration->setObjectName(QStringLiteral("breathDuration"));
    duration->setRange(kBreathDurationMinS, kBreathDurationMaxS);
    duration->setDecimals(2);
    duration->setSingleStep(0.05);
    duration->setSuffix(tr(" s"));
    duration->setValue(a.duration);
    auto* amount = new QSpinBox(&dialog);
    amount->setObjectName(QStringLiteral("breathAmount"));
    amount->setRange(static_cast<int>(std::lround(lumi::loop::kBreathAmountMin * 100.0)), 100);
    amount->setSingleStep(5);
    amount->setSuffix(tr(" %"));
    amount->setValue(static_cast<int>(std::lround(a.amount * 100.0)));
    gridValue->addWidget(new QLabel(tr("Breath"), &dialog), 0, 0);
    gridValue->addWidget(duration, 0, 1);
    gridValue->addWidget(new QLabel(tr("the note before ends that much earlier; the lungs fill over this time"), &dialog), 0, 2);
    gridValue->addWidget(new QLabel(tr("Amount"), &dialog), 1, 0);
    gridValue->addWidget(amount, 1, 1);
    gridValue->addWidget(new QLabel(tr("of the lungs, breathed in (100 % fills them)"), &dialog), 1, 2);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    gridValue->addWidget(buttons, 2, 0, 1, 3);
    if (lumi::ui::executeDialog(dialog) != QDialog::Accepted) return;
    (void)setBreathMark(index, duration->value(), amount->value() / 100.0);
}

void NoteGrid::drawBreath(QPainter& p)
{
    if (!m_breathes) return;
    const QPalette pal = palette();
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(130);
    const int top = breathTop();
    p.setPen(soft);
    p.drawLine(0, top, width(), top);
    p.drawLine(0, top + kBreathHeight - 1, width(), top + kBreathHeight - 1);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    p.drawText(QRect(2, top, kKeyboardWidth - 4, kBreathHeight), Qt::AlignLeft | Qt::AlignVCenter, tr("Breath"));
    p.setClipRect(QRect(kKeyboardWidth, top, viewWidth(), kBreathHeight));
    const QColor on = pal.color(QPalette::Highlight).lighter(130);
    p.setRenderHint(QPainter::Antialiasing, true);
    for (const lumi::loop::BreathMark& a : m_pattern.timeLanes.breath)
    {
        const int x = xOfPosition(a.position);
        if (x < kKeyboardWidth - 20 || x > width()) continue;
        // the breath mark as a comma at the position (as above the staff in sheet music): a head and a tail to the
        // bottom left
        const QPointF header(x, top + 6.5);
        p.setPen(Qt::NoPen);
        p.setBrush(on);
        p.drawEllipse(header, 3.2, 3.2);
        QPainterPath tail(header + QPointF(3.0, 0.5));
        tail.cubicTo(header + QPointF(3.2, 5.0), header + QPointF(0.5, 8.0), header + QPointF(-2.5, 9.5));
        p.setPen(QPen(on, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(tail);
        p.setFont(tiny);
        p.setPen(soft);
        // 34m-10f-8: the amount only if it is not a full breath
        p.drawText(QRect(x + 6, top, 90, kBreathHeight), Qt::AlignLeft | Qt::AlignVCenter,
                   a.amount < 1.0 ? tr("%1 s · %2 %").arg(QString::number(a.duration, 'g', 3), QString::number(std::lround(a.amount * 100.0)))
                                 : tr("%1 s").arg(QString::number(a.duration, 'g', 3)));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setClipping(false);
    p.setFont(font());
}

// --- 34m-10f-6c (sketch AZ1-S a): the Lungs lane ----------------------------------------------------------------------

void NoteGrid::setLungsDisplay(LungsDisplay display)
{
    m_lungs = std::move(display);
    update();
}

double NoteGrid::stepsPerMs() const
{
    return m_bpm > 0.0 && m_perBeat > 0 ? m_bpm / 60000.0 * m_perBeat : 0.0;
}

bool NoteGrid::lungsEmptyAt(int slot) const
{
    return m_breathes && m_lungs.on && m_lungs.states.size() == m_pattern.notes.size() && slot >= 0 &&
           slot < static_cast<int>(m_lungs.ends.size()) && m_lungs.ends[static_cast<std::size_t>(slot)] >= 0;
}

double NoteGrid::lungsEndOf(int slot) const
{
    if (slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return 0.0;
    const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    const double end = noteStart(note) + noteDuration(note);
    if (!lungsEmptyAt(slot)) return end;
    return std::min(end, noteStart(note) + m_lungs.ends[static_cast<std::size_t>(slot)] * stepsPerMs());
}

int NoteGrid::yOfLiters(double liters) const
{
    const double full = std::max(0.1, m_lungs.full);
    const double share = std::clamp(liters / full, 0.0, 1.0);
    // room at the top for the name of the lane in the left column
    return lungsTop() + 24 + static_cast<int>(std::lround((1.0 - share) * (kLungsHeight - 30)));
}

double NoteGrid::airSupplyAt(double position) const
{
    if (!m_breathes || !m_lungs.on || m_lungs.states.empty() || m_lungs.states.size() != m_pattern.notes.size()) return -1.0;
    const double perMs = stepsPerMs();
    double value = m_lungs.states.front().previous;
    for (std::size_t k = 0; k < m_pattern.notes.size(); ++k)
    {
        const LungsState& s = m_lungs.states[k];
        const double a = noteStart(m_pattern.notes[k]);
        // 34m-10f-8 (EA1 a): the inhalation as a ramp before the onset
        const double inhaleFrom = a + (s.inhaleFromMs - s.onsetMs) * perMs;
        const double inhaleTo = a + (s.inhaleToMs - s.onsetMs) * perMs;
        if (k > 0 && position >= inhaleFrom && position < a)
        {
            const double previous = m_lungs.states[k - 1].after;
            return position >= inhaleTo || inhaleTo <= inhaleFrom ? s.previous : previous + (s.previous - previous) * (position - inhaleFrom) / (inhaleTo - inhaleFrom);
        }
        if (a > position) break;
        const double e = a + s.endMs * perMs;
        if (position <= e && e > a)
            value = s.previous + (s.after - s.previous) * (position - a) / (e - a);
        else
            value = s.after;
    }
    return value;
}

void NoteGrid::drawLungs(QPainter& p)
{
    if (!m_breathes) return;
    const QPalette pal = palette();
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(130);
    const int top = lungsTop();
    const QRect lane(kKeyboardWidth, top, viewWidth(), kLungsHeight);
    p.setPen(soft);
    p.drawLine(0, top, width(), top);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    p.drawText(QRect(2, top + 1, kKeyboardWidth - 4, 15), Qt::AlignLeft | Qt::AlignVCenter, tr("Lungs"));
    if (!m_lungs.on)
    {
        // off: grayed out, the way it sounds
        QColor gray = pal.color(QPalette::Text);
        gray.setAlpha(18);
        p.fillRect(lane, gray);
        p.drawText(lane.adjusted(8, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, tr("off – sounds as before"));
        p.setFont(font());
        return;
    }
    const int yFull = yOfLiters(m_lungs.full);
    const int yEmpty = yOfLiters(0.0);
    // the scale in the left column, right-aligned at the height of its line: the full supply at the top, 0 at the bottom
    p.setPen(soft);
    p.drawText(QRect(2, yFull - 7, kKeyboardWidth - 6, 14), Qt::AlignRight | Qt::AlignVCenter,
               tr("%1 l").arg(QString::number(m_lungs.full, 'f', 1)));
    p.drawText(QRect(2, yEmpty - 7, kKeyboardWidth - 6, 14), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("0"));
    p.setClipRect(lane);
    p.setPen(QPen(soft, 1.0, Qt::DashLine));
    p.drawLine(lane.left(), yFull, lane.right(), yFull);
    QColor zeroLine = soft;
    zeroLine.setAlpha(60);
    p.setPen(zeroLine);
    p.drawLine(lane.left(), yEmpty, lane.right(), yEmpty);
    if (m_lungs.states.size() != m_pattern.notes.size() || m_pattern.notes.empty())
    {
        p.setClipping(false);
        p.setFont(font());
        return;  // the levels do not match the notes yet (the thread is still computing)
    }
    const double perMs = stepsPerMs();
    const QColor on = pal.color(QPalette::Highlight).lighter(130);
    const QColor red(226, 75, 74);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPolygonF line;
    const auto x = [&](double position) { return static_cast<double>(kKeyboardWidth) + position * m_stepWidth - m_rollX; };
    double last = m_lungs.states.front().previous;
    line << QPointF(lane.left(), yOfLiters(last));
    for (std::size_t k = 0; k < m_pattern.notes.size(); ++k)
    {
        const LungsState& s = m_lungs.states[k];
        const double a = noteStart(m_pattern.notes[k]);
        const double e = a + s.endMs * perMs;
        // 34m-10f-8 (EA1 a): the inhalation at breath marks as a ramp over its duration, at a gap a jump at the onset
        const double inhaleFrom = a + (s.inhaleFromMs - s.onsetMs) * perMs;
        const double inhaleTo = a + (s.inhaleToMs - s.onsetMs) * perMs;
        line << QPointF(x(inhaleFrom), yOfLiters(last)) << QPointF(x(inhaleTo), yOfLiters(s.previous)) << QPointF(x(a), yOfLiters(s.previous))
              << QPointF(x(e), yOfLiters(s.after));
        last = s.after;
    }
    line << QPointF(lane.right(), yOfLiters(last));
    p.setPen(QPen(on, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(line);
    // red where the supply is empty: from the note at which it runs out to its written end, at zero
    p.setPen(QPen(red, 2.4));
    for (int k = 0; k < static_cast<int>(m_pattern.notes.size()); ++k)
    {
        if (!lungsEmptyAt(k)) continue;
        const Note& n = m_pattern.notes[static_cast<std::size_t>(k)];
        p.drawLine(QPointF(x(lungsEndOf(k)), yEmpty), QPointF(x(noteStart(n) + noteDuration(n)), yEmpty));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setClipping(false);
    p.setFont(font());
}

}  // namespace lumi::loop
