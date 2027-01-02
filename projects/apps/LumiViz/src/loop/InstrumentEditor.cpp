/**
 * @file InstrumentEditor.cpp
 * @brief Loop: the instrument editor — the notes of a base above a
 *        keyboard (stage 9b)
 */

#include "loop/InstrumentEditor.hpp"

#include "UI/widgets/OperationHelp.hpp"  // showMenu, askText: can be queried in tests
#include "UI/widgets/PresetTypeIcons.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/BendCurve.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/PedalPlan.hpp"  // breathFromNotes, lungsStatesInClip (34m-10f-6a)
#include "loop/Voices.hpp"
#include "loop/VoiceRow.hpp"
#include "loop/StrumRow.hpp"
#include "loop/GridRow.hpp"
#include "core/Language.hpp"

#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <bit>
#include <atomic>
#include <cmath>
#include <numeric>
#include <thread>
#include <tuple>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

/// 34m-10f-6a (AZ1-S a): what the summary of the Breath row names — the air of the largest phrase (from one inhalation
/// to the next) and the positions where the supply runs out (the note ends earlier or stays silent), over all
/// occurrences of the pattern; without a clip, one at the start (like `breathFromNotes`).
struct BreathSum
{
    double used = 0.0;
    int empty = 0;
};

BreathSum breathSumOf(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info)
{
    BreathSum sum;
    std::vector<LoopClip> clips;
    for (const Channel& k : loop.channels)
        for (const LoopClip& c : k.clips)
            if (c.pattern == pattern.name) clips.push_back(c);
    if (clips.empty()) clips.push_back(LoopClip(pattern.name, 0, 1));
    const double full = std::clamp(pattern.lungs.airSupplyL, kLungsMinL, kLungsMaxL);
    for (const LoopClip& c : clips)
    {
        const std::vector<LungsState> st = lungsStatesInClip(loop, pattern, c, info);
        const std::vector<int> ends = lungsInClip(loop, pattern, c, info);
        for (std::size_t k = 0; k < st.size(); ++k)
        {
            const bool muted = k < ends.size() && ends[k] == 0;
            if (!muted) sum.used = std::max(sum.used, full - st[k].after);  // the phrase starts full
        }
        sum.empty += static_cast<int>(std::count_if(ends.begin(), ends.end(), [](int e) { return e >= 0; }));
    }
    return sum;
}

const char* const kInstrumentFolder = "loop/lastInstrumentDir";
const char* const kRightClickDeletes = "loop/notesRightClickDeletes";
const char* const kGeometry = "loop/instrumentEditorGeometry";  ///< a path of the window placement: never goes into an
                                                                ///< export
/// F (stage 26c): whether the tab lines are visible — remembered like the placement (not in the test exe)
const char* const kShownTab = "loop/instrumentEditorTab";

bool& geometryRemembered()
{
    static bool on = true;
    return on;
}
constexpr int kPitchCount = kPitchMax - kPitchMin + 1;
constexpr double kVolumeMin = 0.05;  ///< a note does not get softer than this — without volume it would not exist

/// The strings of an instrument; empty if it carries none or cannot be found.
StringSet stringsOf(const QString& soundRef)
{
    Instrument instrument;
    return fetchInstrument(soundRef, instrument) ? instrument.strings : StringSet{};
}

bool blackKey(int height)
{
    const int velocityLevel = ((height % 12) + 12) % 12;
    return velocityLevel == 1 || velocityLevel == 3 || velocityLevel == 6 || velocityLevel == 8 || velocityLevel == 10;
}

int floorDivide(int valueBox, int divisor)
{
    return valueBox >= 0 ? valueBox / divisor : -((-valueBox + divisor - 1) / divisor);
}

}  // namespace

// =============================================================================
// NoteGrid
// =============================================================================

NoteGrid::NoteGrid(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("loopNotes"));
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);  // D (stage 26e-2): chord diagrams from the Chords window
    setMouseTracking(true);  // the mouse cursor shows what a click would do
}

bool NoteGrid::atEdge(const Note& note, int x) const
{
    const int handleWidth = std::clamp(note.length * stepWidth() / 3, kEdge, kEdgeMax);
    return x >= xFromStep(note.step + note.length) - handleWidth;
}

void NoteGrid::showCursor(QPoint place)
{
    Qt::CursorShape shape = Qt::ArrowCursor;
    if (const int slot = noteAt(place); slot >= 0)
        shape = atEdge(m_pattern.notes[static_cast<std::size_t>(slot)], place.x()) ? Qt::SizeHorCursor : Qt::SizeAllCursor;
    else if (place.x() < kKeyboardWidth && pitchAt(place.y()) >= 0)
        shape = Qt::PointingHandCursor;
    else if (m_bow ? bowStrokeAt(place) >= 0 : strumAt(place) >= 0)
        shape = Qt::PointingHandCursor;  // J: a stroke in the Strum lane can be toggled
    else if (m_breathes && place.y() >= breathTop() && place.y() < gridTop() && place.x() >= kKeyboardWidth)
        shape = breathMarkAt(place) >= 0 ? Qt::OpenHandCursor : Qt::CrossCursor;  // 34m-10f-6b
    else if (const int nr = laneAt(place.y()); nr >= 0 && place.y() < tabTop() && place.x() >= kKeyboardWidth)
        // §4q (SPT-2): over a point the open hand, over the line of a jump the double arrow, otherwise the
        // crosshair (a click sets a point); GS-5-3: the pedals open a window
        shape = visibleLanes()[static_cast<std::size_t>(nr)].pedals ? Qt::PointingHandCursor
               : lanePointAt(nr, place) >= 0                           ? Qt::OpenHandCursor
               : jumpLineAt(nr, place) >= 0                        ? Qt::SizeHorCursor
                                                                      : Qt::CrossCursor;
    // S304: the note under the mouse with its manual
    if (const QString text = manualText(noteAt(place)); text != m_manualText)
    {
        m_manualText = text;
        Q_EMIT manualChanged(text);
    }
    // the hint line names the gesture under the mouse (§4q)
    if (const QString gesture = laneGesture(place); gesture != m_gesture)
    {
        m_gesture = gesture;
        Q_EMIT gestureChanged(gesture);
    }
    else if (tabStringAt(place.y()) >= 0)
        // Stage 26c: a number can be dragged to another string, an empty position takes a fret,
        // the name of the string auditions it
        shape = place.x() < kKeyboardWidth ? Qt::PointingHandCursor : tabNoteAt(place) >= 0 ? Qt::SizeVerCursor : Qt::IBeamCursor;
    if (cursor().shape() != shape) setCursor(shape);
}

void NoteGrid::setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat)
{
    m_pattern = pattern;
    m_beats = std::max(1, beatsPerBar);
    m_perBeat = std::max(1, stepsPerBeat);
    m_drag = Drag::None;
    m_frame = {};
    if (selection() < 0) m_selectionStep = m_selectionPitch = -1;
    // 31g: after Undo, for instance — without voices there is no eye left that would show anything again
    const int voices = voiceCount(m_pattern);
    if (m_activeVoice > voices) m_activeVoice = 0;
    if (voices == 0) m_voiceVisible.fill(true);
    alignMarkers();  // what no longer exists drops out of the marks
    m_pasteButton = std::clamp(m_pasteButton, 0, steps());
    m_playhead = std::clamp(m_playhead, 0, std::max(0, steps() - 1));
    if (m_tabStep >= steps()) m_tabStep = m_tabString = -1;  // Stage 26c: the pattern has become shorter
    // if the version that comes back is not the one the move produced, it starts afresh
    if (m_moveValid && m_pattern.notes != m_moveResult.notes) m_moveValid = false;
    setScroll(m_rollX, m_rollY);  // the pattern may have become shorter
    update();
}

// --- Strings (stage 23f; sketch approved, Patrik S133: S-U2 a, S-U2b a) -----------

void NoteGrid::setStrings(const StringSet& strings)
{
    if (strings == m_strings) return;
    m_strings = strings;
    if (m_tabString >= m_strings.count()) m_tabStep = m_tabString = -1;  // Stage 26c
    setScroll(m_rollX, m_rollY);  // the tab lines change the height of the notes
    update();
}

// --- Silent keys (34m-9, NT1 a; sketch approved, Patrik S273) ---------------------

void NoteGrid::setPlayable(std::vector<core_models::PlayableKey> keys)
{
    if (keys == m_playable) return;
    m_playable = std::move(keys);
    update();
}

bool NoteGrid::keySoundsHere(int height) const
{
    return keyIsSounding(m_playable, height);
}

QString NoteGrid::mutedHint(int height) const
{
    if (height < 0 || keySoundsHere(height)) return {};
    // the two nearest playable keys, below and above
    const core_models::PlayableKey* bottom = nullptr;
    const core_models::PlayableKey* top = nullptr;
    for (const core_models::PlayableKey& t : m_playable)
    {
        if (t.note < height) bottom = &t;
        else if (top == nullptr) top = &t;
    }
    const auto name = [](const core_models::PlayableKey& t) {
        return t.naturalTone > 0 ? QStringLiteral("%1 (%2)").arg(toneName(t.note)).arg(t.naturalTone) : toneName(t.note);
    };
    const bool natural = std::any_of(m_playable.begin(), m_playable.end(), [](const core_models::PlayableKey& t) { return t.naturalTone > 0; });
    QString text = natural ? tr("This instrument plays only its natural tones — this note stays silent.")
                         : tr("The core does not play this key — this note stays silent.");
    if (bottom != nullptr && top != nullptr) text += QLatin1Char(' ') + tr("Nearest: %1 or %2").arg(name(*bottom), name(*top));
    else if (bottom != nullptr) text += QLatin1Char(' ') + tr("Nearest: %1").arg(name(*bottom));
    else if (top != nullptr) text += QLatin1Char(' ') + tr("Nearest: %1").arg(name(*top));
    return text;
}

void NoteGrid::plane(std::vector<Handle>* grips, std::vector<StrokePlan>* strokes) const
{
    const std::size_t number = m_pattern.notes.size();
    if (grips != nullptr) grips->assign(number, Handle{});
    if (strokes != nullptr) strokes->assign(number, StrokePlan{});
    if (!m_strings.isStringInstrument()) return;
    // the planning wants the pattern sanitized — during a drag it not always is:
    // plan on a sorted copy and put the result back into the slots
    std::vector<std::size_t> sequence(number);
    std::iota(sequence.begin(), sequence.end(), std::size_t{0});
    std::stable_sort(sequence.begin(), sequence.end(), [this](std::size_t a, std::size_t b) {
        const Note& x = m_pattern.notes[a];
        const Note& y = m_pattern.notes[b];
        return x.step != y.step ? x.step < y.step : x.height < y.height;
    });
    Pattern sorted = m_pattern;
    sorted.notes.clear();
    for (const std::size_t slot : sequence) sorted.notes.push_back(m_pattern.notes[slot]);
    const std::vector<Handle> fretted = gripNotes(sorted, m_strings);
    if (grips != nullptr)
        for (std::size_t k = 0; k < number; ++k) (*grips)[sequence[k]] = fretted[k];
    if (strokes == nullptr) return;
    const std::vector<StrokePlan> plan = planStrokes(sorted, m_strings, fretted, m_beats, m_perBeat);
    for (std::size_t k = 0; k < number; ++k) (*strokes)[sequence[k]] = plan[k];
}

std::vector<Handle> NoteGrid::grips() const
{
    std::vector<Handle> result;
    plane(&result, nullptr);
    return result;
}

// --- Articulations (stage 24e; sketch approved, Patrik S134, S-W5 a) --------------

void NoteGrid::setTempo(double bpm)
{
    if (bpm <= 0.0 || bpm == m_bpm) return;
    m_bpm = bpm;
    update();
}

std::vector<StrokePlan> NoteGrid::strokes() const
{
    std::vector<StrokePlan> result;
    plane(nullptr, &result);
    return result;
}

int NoteGrid::offsetPixels(double offsetMs) const
{
    // a step lasts 60000 / bpm / steps per beat ms and is stepWidth() wide
    const double stepMs = 60000.0 / m_bpm / std::max(1, m_perBeat);
    return static_cast<int>(std::lround(offsetMs / stepMs * stepWidth()));
}

bool NoteGrid::toggleStroke(int step)
{
    if (!m_strings.isStringInstrument()) return false;
    const auto number = std::count_if(m_pattern.notes.begin(), m_pattern.notes.end(),
                                    [step](const Note& n) { return n.step == step; });
    if (number < 1) return false;
    // Follow hand → Down → Up → Together → Follow hand; a single note without Together
    // (on one string the same as Down, S-W15 a); an own Spread stays
    const Stroke* entry = strokeAt(m_pattern, step);
    const StrokeKind now = entry != nullptr ? entry->kind : StrokeKind::Hand;
    const StrokeKind advance = now == StrokeKind::Hand ? StrokeKind::Down
                               : now == StrokeKind::Down ? StrokeKind::Up
                               : now == StrokeKind::Up && number > 1 ? StrokeKind::Together
                                                                       : StrokeKind::Hand;
    Pattern fresh = m_pattern;
    setStroke(fresh, Stroke{step, advance, entry != nullptr ? entry->spreadMs : -1.0});
    const QString name = advance == StrokeKind::Hand ? tr("Follow hand")
                         : advance == StrokeKind::Down ? tr("Down")
                         : advance == StrokeKind::Up ? tr("Up")
                                                      : tr("Together");
    apply(fresh, m_markers, tr("Strum: %1").arg(name));
    return true;
}

std::vector<int> NoteGrid::markedSteps() const
{
    std::vector<int> steps;
    for (const Note& note : m_pattern.notes)
        if (isMarked(note)) steps.push_back(note.step);
    std::sort(steps.begin(), steps.end());
    steps.erase(std::unique(steps.begin(), steps.end()), steps.end());
    return steps;
}

bool NoteGrid::setStrokeKind(StrokeKind kind)
{
    if (!m_strings.isStringInstrument() || m_markers.empty()) return false;
    Pattern fresh = m_pattern;
    for (const int step : markedSteps())
    {
        const Stroke* e = strokeAt(m_pattern, step);
        setStroke(fresh, Stroke{step, kind, e != nullptr ? e->spreadMs : -1.0});
    }
    if (fresh == m_pattern) return false;
    const QString name = kind == StrokeKind::Hand  ? tr("Follow hand")
                         : kind == StrokeKind::Down  ? tr("Down")
                         : kind == StrokeKind::Up ? tr("Up")
                                                   : tr("Together");
    apply(fresh, m_markers, tr("Strum: %1").arg(name));
    return true;
}

bool NoteGrid::setStrokeSpread(double ms)
{
    if (!m_strings.isStringInstrument() || m_markers.empty()) return false;
    const double valueBox = ms < 0.0 ? -1.0 : std::clamp(ms, 0.0, kSpreadMaxMs);
    Pattern fresh = m_pattern;
    for (const int step : markedSteps())
    {
        const Stroke* e = strokeAt(m_pattern, step);
        setStroke(fresh, Stroke{step, e != nullptr ? e->kind : StrokeKind::Hand, valueBox});
    }
    if (fresh == m_pattern) return false;
    apply(fresh, m_markers, valueBox < 0.0 ? tr("Spread: like the pattern") : tr("Spread: %1 ms").arg(valueBox));
    return true;
}

QString NoteGrid::manualText(int slot) const
{
    if (!hasTwoManuals() || slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return {};
    const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    QString text = ((note.articulations & kUpperManual) != 0 ? tr("%1 · upper manual") : tr("%1 · lower manual")).arg(toneName(note.height));
    if (!registerOn(slot)) text += tr(" · silent — no stop of this manual is on");
    return text;
}

bool NoteGrid::toggleArticulation(int bit)
{
    // 34m-8 (sketch S271): Fall, Doit, Growl on a blown instrument, the others on one with strings
    // 34m-10h-4 (XB2 a): Legato and Slide on strings or on an instrument that slurs blown notes; Soft tongue only there
    if ((bit & kUpperManual) != 0) return false;  // S304: this is set by `setManual`
    const bool allowed = (bit & (kReedArticulations | kBlown)) != 0 ? (bit & m_blownWays) == bit
                         : (bit & kSoft) != 0   ? m_slurs
                         : (bit & kConnected) != 0 ? m_slurs || m_strings.isStringInstrument()
                                                   : m_strings.isStringInstrument();
    if (!allowed || m_markers.empty() || (bit & kAllArticulations) == 0) return false;
    // if all marked ones carry it, it goes away — otherwise all of them get it
    bool all = true;
    for (const Note& note : m_pattern.notes)
        if (isMarked(note)) all = all && (note.articulations & bit) != 0;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
    {
        if (!isMarked(note)) continue;
        note.articulations = all ? note.articulations & ~bit : note.articulations | bit;
        // Stage 26d (S-L3 a E): Legato and Slide exclude each other — a note is reached in one way
        if (!all && (bit & kSlurred) != 0) note.articulations &= ~(kSlurred & ~bit);
        // 34m-8 (sketch S271): Fall and Doit exclude each other — a note ends in one way
        if (!all && (bit == kFall || bit == kDoit)) note.articulations &= ~((kFall | kDoit) & ~bit);
    }
    if (fresh == m_pattern) return false;
    apply(fresh, m_markers,
              (all ? tr("%1 off") : tr("%1 on")).arg(bit == kLegato && m_slurs ? tr("Legato") : articulationName(bit)));
    return true;
}

// --- Slurred blown notes (34m-10h-4, XB2 a; sketch approved, Patrik S296) -------------

void NoteGrid::setSlurs(bool on, std::vector<int> soundingKeys)
{
    if (on == m_slurs && soundingKeys == m_soundingKeys) return;
    m_slurs = on;
    m_soundingKeys = std::move(soundingKeys);
    update();
}

Slurs NoteGrid::slurs() const
{
    if (!m_slurs) return {};
    // the planning needs only the grid; what it wants to know about the instrument is given here
    Loop loop;
    loop.stepsPerBeat = m_perBeat;
    InstrumentInfo info;
    info.slurs = true;
    info.blownWays = m_blownWays;  // 37-8e
    info.soundingKeys = m_soundingKeys;
    return slursWithReason(loop, m_pattern, info);
}

bool NoteGrid::setSlurKind(int bit)
{
    if (!m_slurs || m_markers.empty() || (bit != 0 && bit != kLegato && bit != kSoft && bit != kSlide)) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.articulations = (note.articulations & ~kSlurred) | bit;
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, bit == 0 ? tr("Tongued") : tr("%1 on").arg(bit == kLegato ? tr("Legato") : articulationName(bit)));
    return true;
}

QString NoteGrid::brassAbbreviation(int articulations, bool slurred)
{
    QStringList abbreviation;
    if ((articulations & kLegato) != 0 && !slurred) abbreviation << QStringLiteral("L");
    if ((articulations & kSoft) != 0) abbreviation << QStringLiteral("ST");
    if ((articulations & kSlide) != 0) abbreviation << QStringLiteral("SL");
    if (const QString rest = articulationAbbreviation(articulations & kBlown); !rest.isEmpty()) abbreviation << rest;
    return abbreviation.join(QLatin1Char(' '));
}

// --- Tongue, sound and trill (37-8e, RO24 a, RO25 a, sketch approved, Patrik S326; flutes and organ 38-8, FL34 a, FL38 a, S331) --------------

void NoteGrid::setBlownWays(int ways, bool trills, const QString& unshaped)
{
    if (ways == m_blownWays && trills == m_trills && unshaped == m_unshaped) return;
    m_blownWays = ways;
    m_trills = trills;
    m_unshaped = unshaped;
    update();
}

bool NoteGrid::setTrill(int semitones)
{
    if (!m_trills) return false;
    return changeMarkedNotes(
        [semitones](Note& note) {
            note.trill.semitones = semitones;
            sanitizeTrill(note.trill);
        },
        semitones == 0 ? tr("No trill") : semitones == 1 ? tr("Trill: half step") : tr("Trill: whole step"));
}

bool NoteGrid::setTrillValues(double rate, double startS)
{
    if (!m_trills) return false;
    return changeMarkedNotes(
        [rate, startS](Note& note) {
            if (note.trill.semitones == 0) return;
            note.trill.rate = rate;
            note.trill.startS = startS;
            sanitizeTrill(note.trill);
        },
        tr("Edit trill"));
}

QString NoteGrid::trillAbbreviation(int semitones)
{
    if (semitones <= 0) return {};
    const QString whole = semitones > 1 ? QString::number(semitones / 2) : QString();
    return QStringLiteral("tr ") + whole + (semitones % 2 != 0 ? QString::fromUtf8("½") : QString());
}

QString NoteGrid::reedAbbreviation(const Note& note, bool slurred)
{
    QStringList abbreviation;
    if (const QString slur = brassAbbreviation(note.articulations & kSlurred, slurred); !slur.isEmpty()) abbreviation << slur;
    if ((note.articulations & kStaccato) != 0) abbreviation << QString::fromUtf8("•");
    if ((note.articulations & kSlap) != 0) abbreviation << QStringLiteral("Slp");
    if ((note.articulations & kFlutterTongue) != 0) abbreviation << QStringLiteral("Fl");
    if ((note.articulations & kSubtone) != 0) abbreviation << QStringLiteral("Sub");
    if (note.trill.semitones > 0) abbreviation << trillAbbreviation(note.trill.semitones);
    if (const QString rest = articulationAbbreviation(note.articulations & kBlown); !rest.isEmpty()) abbreviation << rest;
    return abbreviation.join(QLatin1Char(' '));
}

bool NoteGrid::trillSounds(const Note& note) const
{
    return note.trill.semitones == 0 || m_soundingKeys.empty() ||
           std::binary_search(m_soundingKeys.begin(), m_soundingKeys.end(), note.height + note.trill.semitones);
}

QString NoteGrid::playingText(int slot) const
{
    QString text = slurText(slot);
    if (!m_trills || slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return text;
    const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    if (trillSounds(note)) return text;
    if (!text.isEmpty()) text += QLatin1Char('\n');
    return text + tr("The trill has no effect: the instrument does not play %1").arg(toneName(note.height + note.trill.semitones));
}

QString NoteGrid::hintOfBlown(int ways, const QString& lane)
{
    if ((ways & kReedArticulations) != 0 && (ways & kSlap) == 0)  // 38-8
    {
        const QString hint = tr("arc = legato, arc with dash (ST) = soft tongue, line with arrow (SL) = slide · • staccato · Fl flutter tongue · tr trill · "
                                "↘ fall · ↗ doit · red ! = not bound or no trill, hover says why · right-click a note, or select notes and press L / T / S: "
                                "bind to the previous note");
        return lane.isEmpty() ? hint : hint + QStringLiteral(" · ") + lane;
    }
    if ((ways & kReedArticulations) != 0)  // 37-8e
        return tr("arc = legato, arc with dash (ST) = soft tongue, line with arrow (SL) = slide · • staccato · Slp slap · Fl flutter "
                  "tongue · Sub subtone · tr trill · Gr growl · ↘ fall · ↗ doit · red ! = not bound or no trill, hover says why · "
                  "right-click a note, or select notes and press L / T / S: bind to the previous note · lane lip: loose −1 · as "
                  "tuned 0 · firm +1");
    return tr("arc = legato, arc with dash (ST) = soft tongue, line with arrow (SL) = slide · Gr growl · "
              "↘ fall · ↗ doit · red ! = not bound, hover says why · right-click a note, or select notes "
              "and press L / T / S: bind to the previous note");
}

void NoteGrid::askTrill()
{
    const auto first = std::find_if(m_pattern.notes.begin(), m_pattern.notes.end(), [this](const Note& n) { return isMarked(n) && n.trill.semitones > 0; });
    if (!m_trills || first == m_pattern.notes.end()) return;
    QDialog prompt(this);
    prompt.setObjectName(QStringLiteral("trillDialog"));
    prompt.setWindowTitle(tr("Edit trill"));
    auto* shape = new QVBoxLayout(&prompt);
    const auto row = [&](const QString& text, const QString& name, double from, double to, double value, const QString& unit) {
        auto* line = new QHBoxLayout;
        line->addWidget(new QLabel(text, &prompt), 1);
        auto* box = new QDoubleSpinBox(&prompt);
        box->setObjectName(name);
        box->setRange(from, to);
        box->setDecimals(2);
        box->setSingleStep(0.1);
        box->setSuffix(unit);
        box->setValue(value);
        line->addWidget(box);
        shape->addLayout(line);
        return box;
    };
    auto* rate = row(tr("Rate: both notes, times per second"), QStringLiteral("trillRate"), core_models::kTrillRateMin, core_models::kTrillRateMax,
                     first->trill.rate, tr(" /s"));
    auto* start = row(tr("Start: the note alone before the trill"), QStringLiteral("trillStart"), 0.0, kTrillStartMaxS, first->trill.startS, tr(" s"));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &prompt);
    connect(buttons, &QDialogButtonBox::accepted, &prompt, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &prompt, &QDialog::reject);
    shape->addWidget(buttons);
    if (lumi::ui::executeDialog(prompt) != QDialog::Accepted) return;
    (void)setTrillValues(rate->value(), start->value());
}

void NoteGrid::addReedMenu(QMenu& menu)
{
    const bool anything = !m_markers.empty();
    if (!m_unshaped.isEmpty())  // FL38 a
    {
        menu.addSeparator();
        QAction* reason = menu.addAction(trTable(m_unshaped));
        reason->setObjectName(QStringLiteral("instrumentUnshaped"));
        reason->setEnabled(false);
    }
    if ((m_blownWays & kReedArticulations) == 0) return;
    menu.addSeparator();
    menu.addAction(tr("Tongue and sound"))->setEnabled(false);  // a heading
    for (const int bit : {kStaccato, kSlap, kFlutterTongue, kSubtone})
    {
        if ((m_blownWays & bit) == 0) continue;  // 38-8
        bool allCarry = anything;
        for (const Note& n : m_pattern.notes)
            if (isMarked(n)) allCarry = allCarry && (n.articulations & bit) != 0;
        QAction* checkBox = menu.addAction(articulationName(bit), this, [this, bit] { (void)toggleArticulation(bit); });
        checkBox->setObjectName(QStringLiteral("instrumentReedArticulation%1").arg(bit));
        checkBox->setCheckable(true);
        checkBox->setChecked(allCarry);
        checkBox->setEnabled(anything);
    }
    if (!m_trills) return;
    menu.addSeparator();
    menu.addAction(tr("Trill"))->setEnabled(false);
    auto* group = new QActionGroup(&menu);
    const std::pair<int, QString> kinds[] = {{0, tr("None")}, {1, tr("Half step above")}, {2, tr("Whole step above")}};
    bool any = false;
    for (const auto& [semitones, name] : kinds)
    {
        bool all = anything;
        for (const Note& n : m_pattern.notes)
            if (isMarked(n)) all = all && n.trill.semitones == semitones, any = any || n.trill.semitones > 0;
        QAction* choice = menu.addAction(name, this, [this, s = semitones] { (void)setTrill(s); });
        choice->setObjectName(QStringLiteral("instrumentTrill%1").arg(semitones));
        choice->setCheckable(true);
        choice->setActionGroup(group);
        choice->setChecked(all);
        choice->setEnabled(anything);
    }
    QAction* edit = menu.addAction(tr("Edit trill..."), this, [this] { askTrill(); });
    edit->setObjectName(QStringLiteral("instrumentTrillEdit"));
    edit->setEnabled(any);
}

QString NoteGrid::slurText(int slot) const
{
    if (slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return {};
    const auto i = static_cast<std::size_t>(slot);
    const int kind = m_pattern.notes[i].articulations & kSlurred;
    const Slurs b = slurs();
    if (kind == 0 || b.previous.size() <= i) return {};
    const QString name = kind == kLegato ? tr("Legato") : articulationName(kind);
    if (b.previous[i] >= 0)
    {
        const QString previous = toneName(m_pattern.notes[static_cast<std::size_t>(b.previous[i])].height);
        return kind == kLegato  ? tr("Legato from %1: bound, without the tongue").arg(previous)
               : kind == kSoft ? tr("Soft tongue from %1: bound, with a soft touch of the tongue").arg(previous)
                               : tr("Slide from %1: glides into this note").arg(previous);
    }
    QString reason;
    switch (b.obstacle[i])
    {
    case SlurObstacle::NoPrevious: reason = tr("there is no free note before it in its voice"); break;
    case SlurObstacle::Muted: reason = tr("the instrument does not play this key"); break;
    case SlurObstacle::PreviousMuted: reason = tr("the instrument does not play the key of the note before"); break;
    case SlurObstacle::EndGesture: reason = tr("the note before ends with a fall or doit"); break;
    case SlurObstacle::Pause: reason = tr("there is a rest of 1 step or more before it"); break;
    case SlurObstacle::Breath: reason = tr("there is a breath mark before it"); break;
    case SlurObstacle::Slap: reason = tr("a slap always starts anew"); break;
    case SlurObstacle::Staccato: reason = tr("the tongue ends the staccato note before"); break;
    case SlurObstacle::Nothing: return {};
    }
    return tr("%1 has no effect: %2 — it starts with the tongue").arg(name, reason);
}

void NoteGrid::drawSlurs(QPainter& p, const Slurs& b, const QColor& color)
{
    for (std::size_t i = 0; i < b.previous.size() && i < m_pattern.notes.size(); ++i)
    {
        if (b.previous[i] < 0) continue;
        const Note& note = m_pattern.notes[i];
        const Note& before = m_pattern.notes[static_cast<std::size_t>(b.previous[i])];
        if (covered(note) || covered(before)) continue;  // 31g
        const double width = stepWidth();
        const double xBefore = xFromStep(before.step), xNote = xFromStep(note.step);
        p.setPen(QPen(color, 1.5));
        p.setBrush(Qt::NoBrush);
        if ((note.articulations & kSlide) != 0)
        {
            // from the second half of the previous one to the start of the note, with an arrow
            const bool upward = note.height >= before.height;
            const QPointF from(xBefore + 0.6 * before.length * width, yOfPitch(before.height) + (before.height == note.height ? rowHeight() / 2.0 : upward ? 1.0 : rowHeight() - 1.0));
            const QPointF to(xNote, yOfPitch(note.height) + rowHeight() / 2.0);
            p.drawLine(from, to);
            const double angle = std::atan2(to.y() - from.y(), to.x() - from.x());
            const QPointF peak[3] = {to, to - QPointF(std::cos(angle - 0.45), std::sin(angle - 0.45)) * 7.0,
                                       to - QPointF(std::cos(angle + 0.45), std::sin(angle + 0.45)) * 7.0};
            p.setBrush(color);
            p.drawPolygon(peak, 3);
            continue;
        }
        // the arc from the middle of the previous note to the middle of the note, above both
        const QPointF a(xBefore + 0.5 * before.length * width, yOfPitch(before.height) - 1.0);
        const QPointF z(xNote + 0.5 * note.length * width, yOfPitch(note.height) - 1.0);
        const double high = std::min(a.y(), z.y()) - 14.0;
        QPainterPath filePath(a);
        filePath.cubicTo(QPointF(a.x() + 0.25 * (z.x() - a.x()), high), QPointF(a.x() + 0.75 * (z.x() - a.x()), high), z);
        p.drawPath(filePath);
        if ((note.articulations & kSoft) != 0)
        {
            // at the highest position of the arc
            QPointF center = a;
            for (int k = 0; k <= 40; ++k)
                if (const QPointF q = filePath.pointAtPercent(k / 40.0); q.y() < center.y()) center = q;
            p.setPen(QPen(color, 2.6));
            p.drawLine(QPointF(center.x() - 6.0, center.y() - 4.0), QPointF(center.x() + 6.0, center.y() - 4.0));
        }
    }
    p.setBrush(Qt::NoBrush);
}

void NoteGrid::askSpread(double defaultValue)
{
    QDialog prompt(this);
    prompt.setObjectName(QStringLiteral("strumSpreadQuestion"));
    prompt.setWindowTitle(tr("Spread"));
    auto* shape = new QVBoxLayout(&prompt);
    shape->addWidget(new QLabel(tr("From one string to the next, for the chords of the selected notes:"), &prompt));
    auto* valueBox = new QDoubleSpinBox(&prompt);
    valueBox->setObjectName(QStringLiteral("strumSpreadValue"));
    valueBox->setRange(-1.0, kSpreadMaxMs);
    valueBox->setDecimals(1);
    valueBox->setSuffix(tr(" ms"));
    // at the very bottom: like the pattern (the Strum row)
    valueBox->setSpecialValueText(tr("Like the pattern (%1 ms)").arg(m_pattern.strum.spreadMs));
    valueBox->setValue(defaultValue);
    shape->addWidget(valueBox);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &prompt);
    connect(buttons, &QDialogButtonBox::accepted, &prompt, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &prompt, &QDialog::reject);
    shape->addWidget(buttons);
    if (lumi::ui::executeDialog(prompt) != QDialog::Accepted) return;
    (void)setStrokeSpread(valueBox->value());
}

QString NoteGrid::articulationName(int bit)
{
    switch (bit)
    {
    case kPalmMute: return tr("Palm mute");
    case kLetRing: return tr("Let ring");
    case kTapping: return tr("Tapping");
    case kHarmonic: return tr("Harmonic");
    case kLegato: return tr("Legato (hammer-on / pull-off)");  // Stage 26d, S-L3 a E
    case kSlide: return tr("Slide");
    case kFall: return tr("Fall");  // 34m-8 (sketch S271)
    case kDoit: return tr("Doit");
    case kGrowl: return tr("Growl");
    case kSoft: return tr("Soft tongue");  // 34m-10h-4
    case kStaccato: return tr("Staccato");  // 37-8e
    case kSlap: return tr("Slap");
    case kFlutterTongue: return tr("Flutter tongue");
    case kSubtone: return tr("Subtone");
    default: return {};
    }
}

QString NoteGrid::articulationAbbreviation(int articulations)
{
    QStringList abbreviation;
    if ((articulations & kPalmMute) != 0) abbreviation << QStringLiteral("PM");
    if ((articulations & kLetRing) != 0) abbreviation << QStringLiteral("LR");
    if ((articulations & kTapping) != 0) abbreviation << QStringLiteral("T");
    if ((articulations & kHarmonic) != 0) abbreviation << QString::fromUtf8("◇");
    // 34m-8 (sketch S271)
    if ((articulations & kGrowl) != 0) abbreviation << QStringLiteral("Gr");
    if ((articulations & kFall) != 0) abbreviation << QString::fromUtf8("↘");
    if ((articulations & kDoit) != 0) abbreviation << QString::fromUtf8("↗");
    return abbreviation.join(QLatin1Char(' '));
}

bool NoteGrid::setString(int position)
{
    const int count = m_bow ? static_cast<int>(m_bow->strings.size()) : m_strings.count();  // 36-8f
    if (m_markers.empty() || position < -1 || position >= count || count == 0) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.stringIndex = position;
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, position < 0 ? tr("String: Auto") : tr("String %1").arg(m_bow ? count - position : stringNumber(m_strings, position)));
    return true;
}

int NoteGrid::strumAt(QPoint place) const
{
    if (strumHeight() == 0 || place.y() < strumTop() || place.y() >= lanesTop()) return -1;
    const int step = stepAt(place.x());
    if (step < 0) return -1;
    const bool occupied = std::any_of(m_pattern.notes.begin(), m_pattern.notes.end(),
                                    [step](const Note& n) { return n.step == step; });
    return occupied ? step : -1;
}

// --- Tab lines (stage 26c; sketch approved, Patrik S137, S-T5 a A, B, F) -------

namespace
{

/// What is written at a note in the tab lines: the fret, without frets the tone name,
/// "!" if it cannot be fretted (B).
QString tabSymbol(const Note& note, const Handle& handleWidth, const StringSet& strings)
{
    if (!handleWidth.playable) return QStringLiteral("!");
    return strings.fretless ? toneName(note.height) : QString::number(handleWidth.fret);
}

/// The tone of an open string without the octave: "E", "F#".
QString stringTone(int height)
{
    QString name = toneName(height);
    while (!name.isEmpty() && (name.back().isDigit() || name.back() == QLatin1Char('-'))) name.chop(1);
    return name;
}

}  // namespace

void NoteGrid::setTabOn(bool on)
{
    if (on == m_tabOn) return;
    m_tabOn = on;
    if (!on) m_tabStep = m_tabString = -1;
    setScroll(m_rollX, m_rollY);  // the notes have become taller or shorter
    update();
}

int NoteGrid::tabStringAt(int y) const
{
    if (tabHeight() == 0 || y < tabTop() + kTabMargin || y >= tabTop() + tabHeight() - kTabMargin) return -1;
    return m_strings.count() - 1 - (y - tabTop() - kTabMargin) / kTabRow;
}

int NoteGrid::tabNoteAt(QPoint place) const
{
    const int position = tabStringAt(place.y());
    if (position < 0 || place.x() < kKeyboardWidth) return -1;
    std::vector<Handle> allGrips;
    std::vector<StrokePlan> allStrokes;
    plane(&allGrips, &allStrokes);
    for (int i = static_cast<int>(m_pattern.notes.size()) - 1; i >= 0; --i)
    {
        const auto slot = static_cast<std::size_t>(i);
        if (allGrips[slot].stringIndex != position || covered(m_pattern.notes[slot])) continue;
        // the number is at the onset; it is hit within the width of one step, at least 16 pixels
        const int left = xFromStep(m_pattern.notes[slot].step) + offsetPixels(allStrokes[slot].offsetMs);
        if (place.x() >= left && place.x() < left + std::max(16, stepWidth())) return i;
    }
    return -1;
}

QString NoteGrid::tabText(int slot) const
{
    if (!m_strings.isStringInstrument() || slot < 0 || slot >= static_cast<int>(m_pattern.notes.size())) return {};
    return tabSymbol(m_pattern.notes[static_cast<std::size_t>(slot)], grips()[static_cast<std::size_t>(slot)], m_strings);
}

QFont NoteGrid::tabFont() const
{
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    return tiny;
}

std::vector<QRect> NoteGrid::tabFields(const std::vector<Handle>& allGrips, const std::vector<StrokePlan>& allStrokes) const
{
    const QFontMetrics mass(tabFont());
    std::vector<QRect> fields(m_pattern.notes.size());
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
    {
        const Note& note = m_pattern.notes[i];
        const Handle& handleWidth = allGrips[i];
        if (handleWidth.stringIndex < 0) continue;
        const int x = xFromStep(note.step) + offsetPixels(allStrokes[i].offsetMs);
        fields[i] = QRect(x + 1, tabLineY(handleWidth.stringIndex) - kTabRow / 2 + 1,
                          mass.horizontalAdvance(tabSymbol(note, handleWidth, m_strings)) + 4, kTabRow - 2);
    }
    return fields;
}

QRect NoteGrid::bendField(std::size_t slot, const std::vector<QRect>& fields) const
{
    if (slot >= m_pattern.notes.size() || fields[slot].isNull() || m_pattern.notes[slot].bend.empty()) return {};
    // above the tip of the arrow, in the band to the line above
    const QRect& field = fields[slot];
    const int y = field.center().y();
    const QString height = bendText(bendHeight(m_pattern.notes[slot].bend));
    const QRect text(field.right() + 10, y - kTabRow, QFontMetrics(tabFont()).horizontalAdvance(height) + 2, kTabRow);
    // Finding S137: with short notes the amount would lie on the next number — then it is not shown
    for (std::size_t j = 0; j < fields.size(); ++j)
        if (j != slot && !fields[j].isNull() && text.intersects(fields[j])) return {};
    return text;
}

QRect NoteGrid::tabBendField(int slot) const
{
    if (!m_strings.isStringInstrument() || tabHeight() == 0 || slot < 0) return {};
    std::vector<Handle> allGrips;
    std::vector<StrokePlan> allStrokes;
    plane(&allGrips, &allStrokes);
    return bendField(static_cast<std::size_t>(slot), tabFields(allGrips, allStrokes));
}

void NoteGrid::setTabMarker(int step, int position)
{
    const bool valid = tabHeight() > 0 && step >= 0 && step < steps() && position >= 0 && position < m_strings.count();
    m_tabStep = valid ? step : -1;
    m_tabString = valid ? position : -1;
    m_tabDigit = -1;  // a new position: the next digit starts a new fret
    update();
}

bool NoteGrid::setFret(int fret)
{
    if (tabHeight() == 0 || m_tabStep < 0 || m_tabString < 0 || m_tabString >= m_strings.count()) return false;
    if (fret < 0 || fret > highestFret(m_strings)) return false;  // since 34k-8e/8f: the limit of the instrument
    const int height = m_strings.openNote[static_cast<std::size_t>(m_tabString)] + m_strings.capo + fret;
    if (height < kPitchMin || height > kPitchMax) return false;
    // if there already is a note on this string at the step, it gets the fret
    const std::vector<Handle> allGrips = grips();
    int slot = -1;
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        if (m_pattern.notes[i].step == m_tabStep && allGrips[i].stringIndex == m_tabString) slot = static_cast<int>(i);
    Pattern fresh = m_pattern;
    if (slot >= 0)
    {
        Note& note = fresh.notes[static_cast<std::size_t>(slot)];
        if (note.height == height && note.stringIndex == m_tabString) return false;
        if (note.height != height && occupied(m_tabStep, height, slot)) return false;  // the same tone already sounds there
        note.height = height;
        note.stringIndex = m_tabString;  // the tabs always set the string (S-M2 a)
    }
    else
    {
        if (occupied(m_tabStep, height, -1)) return false;
        Note note{m_tabStep, 1, height, 1.0};  // as long as a click in the piano roll
        note.stringIndex = m_tabString;
        note.voice = voiceForNew();
        fresh.notes.push_back(note);
    }
    return apply(fresh, {{m_tabStep, height}}, m_strings.fretless ? tr("Note %1").arg(toneName(height)) : tr("Fret %1").arg(fret));
}

bool NoteGrid::placeOnString(int slot, int position)
{
    if (!m_strings.isStringInstrument() || slot < 0 || slot >= static_cast<int>(m_pattern.notes.size()) || position < 0 ||
        position >= m_strings.count())
        return false;
    Pattern fresh = m_pattern;
    Note& note = fresh.notes[static_cast<std::size_t>(slot)];
    if (note.stringIndex == position) return false;
    note.stringIndex = position;  // the same tone; if it cannot be fretted there, the note shows "!"
    apply(fresh, {{note.step, note.height}}, tr("String %1").arg(stringNumber(m_strings, position)));
    return true;
}

// --- Chord diagrams (stage 26e-2; S-T5 a D, S-T8 a D) -----------------------------------

bool NoteGrid::setChord(const Chord& placement, int step, int reference)
{
    if (step < 0 || step >= steps()) return false;
    // a chord diagram is already shifted (reference 0), a voicing lies on its lowest tone;
    // one step long, like a typed number
    std::vector<Note> newNotes = chordNotes(placement, m_strings, step, 1, placement.isChordDiagram() ? 0 : reference);
    if (newNotes.empty()) return false;
    const int voice = voiceForNew();  // 31g
    for (Note& note : newNotes) note.voice = voice;
    // whatever lies at the step on one of its strings or plays one of its tones gives way
    const std::vector<Handle> allGrips = grips();
    Pattern fresh = m_pattern;
    fresh.notes.clear();
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
    {
        const Note& old = m_pattern.notes[i];
        const bool givesWay = old.step == step && std::any_of(newNotes.begin(), newNotes.end(), [&](const Note& n) {
                                return (n.stringIndex >= 0 && n.stringIndex == allGrips[i].stringIndex) || n.height == old.height;
                            });
        if (!givesWay) fresh.notes.push_back(old);
    }
    std::vector<NotePlace> markers;
    for (const Note& n : newNotes)
    {
        fresh.notes.push_back(n);
        markers.push_back({n.step, n.height});
    }
    return apply(fresh, markers, tr("Chord %1").arg(placement.title));
}

void NoteGrid::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasFormat(QLatin1String(ChordWindow::kMimeType))) event->acceptProposedAction();
}

void NoteGrid::dragMoveEvent(QDragMoveEvent* event)
{
    if (stepAt(event->position().toPoint().x()) >= 0)
        event->acceptProposedAction();
    else
        event->ignore();
}

void NoteGrid::dropEvent(QDropEvent* event)
{
    const QStringList parts =
        QString::fromUtf8(event->mimeData()->data(QLatin1String(ChordWindow::kMimeType))).split(QLatin1Char('\n'));
    const int step = stepAt(event->position().toPoint().x());
    Chord chord;
    if (parts.size() < 2 || step < 0 || !getChord(parts[0], chord)) return event->ignore();
    if (!chord.isChordDiagram())
    {
        // a voicing (S-T6 a): the lowest tone on the line under the mouse, otherwise as in the window
        const int row = pitchAt(event->position().toPoint().y());
        if (!setChord(chord, step, row >= 0 ? row : parts[1].toInt())) return event->ignore();
        event->acceptProposedAction();
        return;
    }
    const std::optional<Chord> placement = shiftedChordDiagram(chord, parts[1].toInt());
    if (!placement || !setChord(*placement, step)) return event->ignore();
    event->acceptProposedAction();
}

// --- Legato, Slide, Bend (stage 26d; S-L3 a A–G, S-T5 a C, E) ----------------------

bool NoteGrid::changeMarked(const std::function<void(Note&)>& change, const QString& what)
{
    return m_strings.isStringInstrument() && changeMarkedNotes(change, what);
}

bool NoteGrid::changeMarkedNotes(const std::function<void(Note&)>& change, const QString& what)
{
    if (m_markers.empty()) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) change(note);
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, what);
    return true;
}

const std::vector<double>& NoteGrid::bendHeights()
{
    // ½, full, 1½, 2 — up to the limit from S-L15 b (four semitones)
    static const std::vector<double> kBendHeights = {1.0, 2.0, 3.0, 4.0};
    return kBendHeights;
}

QString NoteGrid::bendTemplateName(BendTemplate kind)
{
    switch (kind)
    {
    case BendTemplate::None: return tr("None");
    case BendTemplate::Bend: return tr("Bend");
    case BendTemplate::BendRelease: return tr("Bend and release");
    case BendTemplate::PreBend: return tr("Pre-bend");
    case BendTemplate::PreBendRelease: return tr("Pre-bend and release");
    }
    return {};
}

bool NoteGrid::setBendTemplate(BendTemplate kind)
{
    return changeMarked(
        [kind](Note& note) {
            const double height = bendHeight(note.bend);
            note.bend = bendTemplate(kind, height > 0.0 ? height : 2.0);  // without a bend: a whole tone, "full"
        },
        kind == BendTemplate::None ? tr("No bend") : tr("Bend: %1").arg(bendTemplateName(kind)));
}

bool NoteGrid::setBendHeight(double semitones)
{
    if (semitones <= 0.0) return false;
    return changeMarked(
        [semitones](Note& note) {
            if (note.bend.empty())
            {
                note.bend = bendTemplate(BendTemplate::Bend, semitones);
                return;
            }
            if (const auto kind = bendTemplateOf(note.bend); kind && *kind != BendTemplate::None)
            {
                note.bend = bendTemplate(*kind, semitones);  // the template keeps its shape
                return;
            }
            const double old = bendHeight(note.bend);  // an own curve is stretched
            for (BendPoint& point : note.bend) point.semitones = point.semitones * semitones / old;
            sanitizeBend(note.bend);
        },
        tr("Bend: %1").arg(bendText(semitones)));
}

bool NoteGrid::setBend(std::vector<BendPoint> points)
{
    sanitizeBend(points);
    return changeMarked([&points](Note& note) { note.bend = points; }, points.empty() ? tr("No bend") : tr("Edit bend"));
}

void NoteGrid::askBend()
{
    if (!m_strings.isStringInstrument() || m_markers.empty()) return;
    const int slot = selection();
    const std::vector<BendPoint> now = slot >= 0 ? m_pattern.notes[static_cast<std::size_t>(slot)].bend : std::vector<BendPoint>{};
    QDialog prompt(this);
    prompt.setObjectName(QStringLiteral("bendDialog"));
    prompt.setWindowTitle(tr("Edit bend"));
    auto* shape = new QVBoxLayout(&prompt);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Template"), &prompt));
    auto* templateValue = new QComboBox(&prompt);
    templateValue->setObjectName(QStringLiteral("bendTemplate"));
    for (const BendTemplate kind : {BendTemplate::None, BendTemplate::Bend, BendTemplate::BendRelease, BendTemplate::PreBend,
                                  BendTemplate::PreBendRelease})
        templateValue->addItem(bendTemplateName(kind), static_cast<int>(kind));
    row->addWidget(templateValue);
    row->addSpacing(12);
    row->addWidget(new QLabel(tr("Height"), &prompt));
    auto* height = new QComboBox(&prompt);
    height->setObjectName(QStringLiteral("bendHeight"));
    for (const double h : bendHeights()) height->addItem(bendText(h), h);
    row->addWidget(height);
    row->addStretch(1);
    shape->addLayout(row);
    auto* curve = new BendCurve(&prompt);
    curve->setPoints(now);
    shape->addWidget(curve, 1);
    auto* hint = new QLabel(tr("Drag a point · double-click an empty spot to add one, a point to remove it · "
                                  "left to right: the length of the note"),
                               &prompt);
    hint->setEnabled(false);
    hint->setWordWrap(true);
    shape->addWidget(hint);
    // what the curve currently is: a template (otherwise no choice — an own shape) and its height
    const auto showSelection = [templateValue, height, curve] {
        std::vector<BendPoint> points = curve->points();
        sanitizeBend(points);
        const std::optional<BendTemplate> kind = bendTemplateOf(points);
        const QSignalBlocker templateBlocker(templateValue);
        const QSignalBlocker heightBlocker(height);
        templateValue->setCurrentIndex(kind ? templateValue->findData(static_cast<int>(*kind)) : -1);
        const int position = height->findData(bendHeight(points));
        if (position >= 0) height->setCurrentIndex(position);
    };
    if (height->findData(bendHeight(now)) < 0) height->setCurrentIndex(height->findData(2.0));
    showSelection();
    const auto applySelection = [templateValue, height, curve] {
        const auto kind = templateValue->currentIndex() < 0 ? BendTemplate::Bend : static_cast<BendTemplate>(templateValue->currentData().toInt());
        curve->setPoints(bendTemplate(kind, height->currentData().toDouble()));
    };
    connect(templateValue, &QComboBox::activated, &prompt, applySelection);
    connect(height, &QComboBox::activated, &prompt, applySelection);
    connect(curve, &BendCurve::changed, &prompt, showSelection);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &prompt);
    connect(buttons, &QDialogButtonBox::accepted, &prompt, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &prompt, &QDialog::reject);
    shape->addWidget(buttons);
    prompt.resize(480, 320);
    if (lumi::ui::executeDialog(prompt) != QDialog::Accepted) return;
    (void)setBend(curve->points());
}

void NoteGrid::drawTab(QPainter& p, const std::vector<Handle>& allGrips, const std::vector<StrokePlan>& allStrokes)
{
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor on = pal.color(QPalette::Highlight);
    QColor soft = text;
    soft.setAlpha(130);
    const int top = tabTop();
    const int high = tabHeight();
    p.setFont(tabFont());
    p.setPen(soft);
    p.drawLine(0, top + high - 1, width(), top + high - 1);
    // on the left in the keyboard column: number and tone of the open string (with a capo the sounding one)
    for (int position = 0; position < m_strings.count(); ++position)
    {
        const int y = tabLineY(position);
        p.setPen(soft);
        p.drawText(QRect(4, y - kTabRow / 2, kKeyboardWidth - 8, kTabRow), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("%1  %2")
                       .arg(stringNumber(m_strings, position))
                       .arg(stringTone(m_strings.openNote[static_cast<std::size_t>(position)] + m_strings.capo)));
    }
    p.setClipRect(QRect(kKeyboardWidth, top, viewWidth(), high));
    const int right = std::min(width(), xFromStep(steps()));
    QColor line = text;
    line.setAlpha(90);
    p.setPen(QPen(line, 1.0));
    for (int position = 0; position < m_strings.count(); ++position) p.drawLine(kKeyboardWidth, tabLineY(position), right, tabLineY(position));
    // the tab marker: a typed fret lands there
    if (m_tabStep >= 0 && m_tabString >= 0)
    {
        const QRect marker(xFromStep(m_tabStep), tabLineY(m_tabString) - kTabRow / 2, stepWidth(), kTabRow);
        QColor area = on;
        area.setAlpha(60);
        p.setPen(QPen(on, 1.2));
        p.setBrush(area);
        p.drawRect(marker.adjusted(0, 0, -1, -1));
        p.setBrush(Qt::NoBrush);
    }
    // per note the field of its number — for the signs between two numbers (stage 26d)
    const std::vector<QRect> fields = tabFields(allGrips, allStrokes);
    const bool colored = voicesColored();  // 31g
    // first duration and bend, the numbers on top: a number always stays readable (finding S137)
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
    {
        const Note& note = m_pattern.notes[i];
        if (fields[i].isNull()) continue;
        if (covered(note)) continue;  // 31g: of a hidden one only the number, pale
        const QRect& field = fields[i];
        const int y = field.center().y();
        // the duration: a pale line behind the number
        QColor duration = colored ? voiceColor(note.voice) : on;
        duration.setAlpha(m_pattern.muted ? 40 : 80);
        p.setPen(QPen(duration, 3.0, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(field.left() + 1, y, field.left() - 1 + note.length * stepWidth() - 2, y);
        // Stage 26d (S-T5 a C, S-L3 a D, E): the bend as an arrow upwards with its amount — the amount only
        // where it covers no other number; otherwise the tooltip names it
        if (!note.bend.empty())
        {
            const QPointF foot(field.right() + 2, y);
            const QPointF peak(field.right() + 8, y - kTabRow / 2.0 + 1);
            QPainterPath arrow(foot);
            arrow.quadTo(QPointF(peak.x(), foot.y()), peak);
            p.setPen(QPen(text, 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawPath(arrow);
            p.drawLine(peak, peak + QPointF(-3, 3));
            p.drawLine(peak, peak + QPointF(3, 3));
            if (const QRect height = bendField(i, fields); !height.isNull())
                p.drawText(height, Qt::AlignLeft | Qt::AlignVCenter, bendText(bendHeight(note.bend)));
        }
    }
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
    {
        const Note& note = m_pattern.notes[i];
        const Handle& handleWidth = allGrips[i];
        if (fields[i].isNull()) continue;
        const QRect& field = fields[i];
        const bool marked = isMarked(note);
        // the number cuts the line: a field in the background colour, highlighted when marked
        p.setPen(Qt::NoPen);
        p.setBrush(marked ? on : pal.color(QPalette::Base));
        p.drawRect(field);
        p.setBrush(Qt::NoBrush);
        p.setPen(covered(note) ? soft : !handleWidth.playable ? QColor(226, 75, 74) : marked ? pal.color(QPalette::HighlightedText) : text);
        p.drawText(field, Qt::AlignCenter, tabSymbol(note, handleWidth, m_strings));
        // connected without a previous one: a "!"
        if (handleWidth.connectionMissing)
        {
            p.setPen(QColor(226, 75, 74));
            p.drawText(QRect(field.left() - 8, field.top(), 7, field.height()), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("!"));
        }
    }
    // A–C: between two numbers on the same line — an arc with h or p, a "/" or "\" for the slide
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
    {
        const Note& note = m_pattern.notes[i];
        const int previous = allGrips[i].previous;
        if (previous < 0 || (note.articulations & kConnected) == 0 || fields[i].isNull()) continue;
        const QRect& a = fields[static_cast<std::size_t>(previous)];
        const QRect& b = fields[i];
        if (a.isNull()) continue;
        const Note& before = m_pattern.notes[static_cast<std::size_t>(previous)];
        if (covered(note) || covered(before)) continue;
        p.setPen(QPen(text, 1.2));
        p.setBrush(Qt::NoBrush);
        if ((note.articulations & kSlide) != 0)
        {
            const bool upward = note.height >= before.height;
            const int center = b.center().y();
            p.drawLine(QPoint(a.right() + 3, upward ? center + 3 : center - 3), QPoint(b.left() - 2, upward ? center - 3 : center + 3));
            continue;
        }
        const QPointF from(a.center().x(), a.top());
        const QPointF to(b.center().x(), b.top());
        const double slurTop = a.top() - 6.0;
        QPainterPath filePath(from);
        filePath.cubicTo(QPointF(from.x(), slurTop), QPointF(to.x(), slurTop), to);
        p.drawPath(filePath);
        p.drawText(QRectF((from.x() + to.x()) / 2.0 - 6, slurTop - 10, 12, 10), Qt::AlignCenter,
                   note.height >= before.height ? QStringLiteral("h") : QStringLiteral("p"));
    }
    // when dragging a number: the string it would land on
    if (m_drag == Drag::TabString && m_tabTarget >= 0)
    {
        QColor target = on;
        target.setAlpha(110);
        p.setPen(QPen(target, 2.0, Qt::DashLine));
        p.drawLine(kKeyboardWidth, tabLineY(m_tabTarget), right, tabLineY(m_tabTarget));
    }
    p.setClipping(false);
    p.setFont(font());
}

bool NoteGrid::event(QEvent* event)
{
    // Stage 28d: in the lanes over time — for every instrument
    if (event->type() == QEvent::ToolTip && laneTooltip(*static_cast<QHelpEvent*>(event))) return true;
    // 34m-10f-6b: a breath mark names its duration
    if (event->type() == QEvent::ToolTip)
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        if (const int character = breathMarkAt(help->pos()); character >= 0)
        {
            const lumi::loop::BreathMark& a = m_pattern.timeLanes.breath[static_cast<std::size_t>(character)];
            QToolTip::showText(help->globalPos(),
                               tr("Breath mark: %1 s — the note sounding into it ends %1 s before it; breathes in %2 % of the lungs")
                                   .arg(QString::number(a.duration, 'g', 3), QString::number(std::lround(a.amount * 100.0))),
                               this);
            return true;
        }
        // 34m-10f-6c: in the Lungs lane, the supply at the cursor and the flow of the note there
        if (m_breathes && help->pos().y() >= lungsTop() && help->pos().x() >= kKeyboardWidth)
        {
            if (!m_lungs.on)
            {
                QToolTip::showText(help->globalPos(), tr("Lungs off: every note sounds as long as it is written"), this);
                return true;
            }
            const double position = positionAt(help->pos().x(), true);
            const double airSupply = airSupplyAt(position);
            if (airSupply < 0.0) return true;
            QString text = tr("%1 l left here").arg(QString::number(airSupply, 'f', 2));
            for (std::size_t k = 0; k < m_pattern.notes.size() && k < m_lungs.states.size(); ++k)
            {
                const Note& n = m_pattern.notes[k];
                const LungsState& s = m_lungs.states[k];
                if (position < noteStart(n) || position > noteStart(n) + noteDuration(n) || s.endMs <= 0.0) continue;
                text += tr(" · %1 uses %2 l/s").arg(toneName(n.height), QString::number((s.previous - s.after) / (s.endMs / 1000.0), 'f', 2));
                if (lungsEmptyAt(static_cast<int>(k))) text += tr(" — the lungs run empty here, the rest stays silent");
                break;
            }
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
    }
    // 34m-9 (NT1 a): a note or a key the core does not play
    if (event->type() == QEvent::ToolTip && !m_playable.empty())
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        const int slot = noteAt(help->pos());
        const int height = slot >= 0 ? m_pattern.notes[static_cast<std::size_t>(slot)].height
                          : help->pos().x() < kKeyboardWidth ? pitchAt(help->pos().y())
                                                             : -1;
        if (const QString text = mutedHint(height); !text.isEmpty())
        {
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
    }
    // 36-8f: the stroke under the mouse, or string, stroke and binding of the note
    if (event->type() == QEvent::ToolTip && m_bow)
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        QString text = bowText(noteAt(help->pos()));
        if (const QString stroke = strokeText(bowStrokeAt(help->pos())); !stroke.isEmpty())
            text = tr("%1 — click: Alternate, Down, Up in turn. Down and up do not sound different yet").arg(stroke);
        if (!text.isEmpty())
        {
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
    }
    // S304 (RG2 a): the manual of the note and whether a register plucks there
    if (event->type() == QEvent::ToolTip && hasTwoManuals())
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        if (const QString text = manualText(noteAt(help->pos())); !text.isEmpty())
        {
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
    }
    // 34m-10h-4 (XB2 a): how a note is slurred — or why not
    if (event->type() == QEvent::ToolTip && m_slurs)
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        if (const QString text = playingText(noteAt(help->pos())); !text.isEmpty())
        {
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
    }
    if (event->type() == QEvent::ToolTip && m_strings.isStringInstrument())
    {
        const auto* help = static_cast<QHelpEvent*>(event);
        // J: in the Strum lane, say what applies and what a click does
        if (const int step = strumAt(help->pos()); step >= 0)
        {
            const Stroke* entry = strokeAt(m_pattern, step);
            const StrokeKind kind = entry != nullptr ? entry->kind : StrokeKind::Hand;
            const QString name = kind == StrokeKind::Hand  ? tr("Follow hand")
                                 : kind == StrokeKind::Down  ? tr("Down")
                                 : kind == StrokeKind::Up ? tr("Up")
                                                           : tr("Together");
            QToolTip::showText(help->globalPos(),
                               tr("Strum: %1 — click: Follow hand, Down, Up, Together in turn; "
                                  "right-click a note: Strum, Spread...")
                                   .arg(name),
                               this);
            return true;
        }
        // Stage 26c: an empty position of the tab lines says what a click does
        if (const int position = tabStringAt(help->pos().y()); position >= 0 && tabNoteAt(help->pos()) < 0)
        {
            QToolTip::showText(help->globalPos(),
                               tr("String %1 (%2): click here and type a fret — two digits quickly for 10 and up")
                                   .arg(stringNumber(m_strings, position))
                                   .arg(stringTone(m_strings.openNote[static_cast<std::size_t>(position)] + m_strings.capo)),
                               this);
            return true;
        }
        if (const int slot = std::max(noteAt(help->pos()), tabNoteAt(help->pos())); slot >= 0)
        {
            const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
            const Handle handleWidth = grips()[static_cast<std::size_t>(slot)];
            const int numberText = stringNumber(m_strings, handleWidth.stringIndex);
            QString text = !handleWidth.playable ? tr("Not playable on any free string — sounds on string %1").arg(numberText)
                                           : tr("String %1, fret %2").arg(numberText).arg(handleWidth.fret);
            if (handleWidth.playable && note.stringIndex >= 0 && note.stringIndex == handleWidth.stringIndex) text += tr(" — set by you");
            if (note.stringIndex >= 0 && note.stringIndex != handleWidth.stringIndex)
                text += tr(" (set to string %1, which cannot play it here)").arg(stringNumber(m_strings, note.stringIndex));
            // Finding S137: the amount of the bend is given here, too — in the tab lines it is missing where there is
            // no room
            if (!note.bend.empty()) text += tr(", bend %1").arg(bendText(bendHeight(note.bend)));
            if (tabNoteAt(help->pos()) == slot) text += tr(" — drag to another line: the same note on that string");
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
        QToolTip::hideText();
        event->ignore();
        return true;
    }
    return QWidget::event(event);
}

int NoteGrid::stepUnder(int x) const
{
    return floorDivide(x - kKeyboardWidth + m_rollX, stepWidth());
}

int NoteGrid::pitchUnder(int y) const
{
    return kPitchMax - floorDivide(y - gridTop() + m_rollY, rowHeight());
}

bool NoteGrid::markable(NotePlace place) const
{
    const int slot = findNote(m_pattern, place);
    return slot >= 0 && !covered(m_pattern.notes[static_cast<std::size_t>(slot)]);
}

void NoteGrid::alignMarkers()
{
    if (!markable({m_selectionStep, m_selectionPitch})) m_selectionStep = m_selectionPitch = -1;
    std::vector<NotePlace> existing;
    for (const NotePlace& place : m_markers)
        if (markable(place) && std::find(existing.begin(), existing.end(), place) == existing.end())
            existing.push_back(place);
    if (existing.size() <= 1)
    {
        // a single mark follows the selected note
        m_markers.clear();
        if (selection() >= 0) m_markers.push_back({m_selectionStep, m_selectionPitch});
        return;
    }
    m_markers = std::move(existing);
    // the selected one belongs to the marked ones — otherwise the first of them becomes it
    if (std::find(m_markers.begin(), m_markers.end(), NotePlace{m_selectionStep, m_selectionPitch}) == m_markers.end())
    {
        m_selectionStep = m_markers.front().step;
        m_selectionPitch = m_markers.front().height;
    }
}

bool NoteGrid::isMarked(const Note& note) const
{
    return std::find(m_markers.begin(), m_markers.end(), NotePlace{note.step, note.height}) != m_markers.end();
}

void NoteGrid::mark(const std::vector<NotePlace>& places)
{
    std::vector<NotePlace> fresh;
    for (const NotePlace& place : places)
        if (markable(place) && std::find(fresh.begin(), fresh.end(), place) == fresh.end()) fresh.push_back(place);
    // the selected note: stays if it is among them — otherwise the first
    const bool included = std::find(fresh.begin(), fresh.end(), NotePlace{m_selectionStep, m_selectionPitch}) != fresh.end();
    if (!included)
    {
        m_selectionStep = fresh.empty() ? -1 : fresh.front().step;
        m_selectionPitch = fresh.empty() ? -1 : fresh.front().height;
    }
    if (fresh == m_markers && included) return;
    m_markers = std::move(fresh);
    update();
    Q_EMIT selectionChanged();
}

void NoteGrid::toggleMark(NotePlace place)
{
    if (!markable(place)) return;
    std::vector<NotePlace> fresh = m_markers;
    const auto slot = std::find(fresh.begin(), fresh.end(), place);
    if (slot == fresh.end())
    {
        fresh.push_back(place);
        m_selectionStep = place.step;  // the one added last is the selected one
        m_selectionPitch = place.height;
    }
    else
    {
        fresh.erase(slot);
        m_selectionStep = fresh.empty() ? -1 : fresh.back().step;
        m_selectionPitch = fresh.empty() ? -1 : fresh.back().height;
    }
    m_markers = std::move(fresh);
    update();
    Q_EMIT selectionChanged();
}

void NoteGrid::markAll()
{
    std::vector<NotePlace> all;
    for (const Note& note : m_pattern.notes) all.push_back({note.step, note.height});
    mark(all);
    // B3 a: Ctrl+A takes the whole pattern as the time span
    m_timeSpan = std::pair<int, int>{0, steps()};
    m_timeSpanMarkers = m_markers;
}

std::optional<std::pair<int, int>> NoteGrid::timeSpan() const
{
    return m_timeSpan && m_markers == m_timeSpanMarkers ? m_timeSpan : std::nullopt;
}

void NoteGrid::setPlayhead(int step)
{
    const int fresh = std::clamp(step, 0, std::max(0, steps() - 1));
    if (fresh == m_playhead) return;
    m_playhead = fresh;
    update();
    Q_EMIT playheadSelected(m_playhead);
}

void NoteGrid::setInsertMarker(int step)
{
    const int fresh = std::clamp(step, 0, steps());
    if (fresh == m_pasteButton) return;
    m_pasteButton = fresh;
    update();
    Q_EMIT selectionChanged();
}

bool NoteGrid::apply(const Pattern& fresh, const std::vector<NotePlace>& markers, const QString& what)
{
    if (!hiddenStay(m_pattern, fresh))  // 31g: hidden notes do not change
    {
        reportHidden();
        return false;
    }
    const bool different = fresh != m_pattern;  // since stage 24e the strokes as well (J), not only the notes
    m_pattern = fresh;
    m_markers = markers;
    m_selectionStep = markers.empty() ? -1 : markers.front().step;
    m_selectionPitch = markers.empty() ? -1 : markers.front().height;
    alignMarkers();  // 31g: pasted notes may lie in a hidden voice
    update();
    Q_EMIT selectionChanged();
    if (different) Q_EMIT changed(m_pattern, what);
    return true;
}

void NoteGrid::setMessage(const NoteRemainder& rest)
{
    // leave nothing out silently: say what did not fit
    QStringList parts;
    if (rest.path > 0) parts << tr("%n note(s) did not fit into the pattern", nullptr, rest.path);
    if (rest.shortened > 0) parts << tr("%n note(s) shortened at the end of the pattern", nullptr, rest.shortened);
    m_message = parts.join(QStringLiteral(", "));
}

bool NoteGrid::copy()
{
    const NoteCopy copy = copyNotes(m_pattern, m_markers, timeSpan());
    if (copy.empty()) return false;
    m_copy = copy;
    m_message.clear();
    Q_EMIT selectionChanged();  // Paste is possible now
    return true;
}

bool NoteGrid::cutOut()
{
    if (!copy()) return false;
    return deleteSelection();
}

bool NoteGrid::insertAt(int step)
{
    if (m_copy.empty() || m_drag != Drag::None) return false;
    Pattern fresh = m_pattern;
    std::vector<NotePlace> inserted;
    setMessage(insertNotes(fresh, m_copy, step, steps(), &inserted));
    m_moveValid = false;
    if (inserted.empty())
    {
        Q_EMIT selectionChanged();
        return false;
    }
    return apply(fresh, inserted, tr("Paste notes"));
}

bool NoteGrid::paste()
{
    if (!insertAt(m_pasteButton)) return false;
    // the marker moves on: another Ctrl+V fills the next section
    setInsertMarker(m_pasteButton + m_copy.steps);
    return true;
}

bool NoteGrid::duplicate()
{
    if (m_drag != Drag::None) return false;
    const NoteCopy copy = copyNotes(m_pattern, m_markers, timeSpan());
    if (copy.empty()) return false;
    int first = m_markers.front().step;
    for (const NotePlace& place : m_markers) first = std::min(first, place.step);
    if (const auto space = timeSpan()) first = std::min(first, space->first);  // B3 a: behind the frame
    Pattern fresh = m_pattern;
    std::vector<NotePlace> inserted;
    setMessage(insertNotes(fresh, copy, first + copy.steps, steps(), &inserted));
    m_moveValid = false;
    if (inserted.empty())
    {
        Q_EMIT selectionChanged();
        return false;
    }
    return apply(fresh, inserted, tr("Duplicate notes"));
}

bool NoteGrid::moveMarked(int stepOffset, int pitchOffset, bool wrapAround)
{
    if (m_markers.empty() || m_drag != Drag::None) return false;
    // a sequence of key presses counts from the state at the first press: that way
    // whatever the selection covers on its way stays in place
    if (!m_moveValid || m_moveWrapAround != wrapAround || m_markers != m_moveMarkers ||
        m_pattern.notes != m_moveResult.notes)
    {
        m_moveBase = m_pattern;
        m_movePlaces = m_markers;
        m_moveStep = 0;
        m_dragPitch = 0;
        m_moveWrapAround = wrapAround;
    }
    const int number = steps();
    const int totalStep =
        wrapAround ? (m_moveStep + stepOffset) % std::max(1, number) : m_moveStep + stepOffset;
    const int fullPitch = m_dragPitch + pitchOffset;
    Pattern fresh = m_moveBase;
    std::vector<NotePlace> places = m_movePlaces;
    int shortened = 0;
    if (totalStep != 0 || fullPitch != 0)
    {
        const bool worked = wrapAround ? rotateNotes(fresh, places, totalStep, number, &shortened)
                                  : shiftNotes(fresh, places, totalStep, fullPitch, number);
        if (!worked) return false;  // at the edge: nothing moves (V3 a)
    }
    m_moveStep = totalStep;
    m_dragPitch = fullPitch;
    m_moveResult = fresh;
    m_moveMarkers = places;
    m_moveValid = true;
    NoteRemainder rest;
    rest.shortened = shortened;
    setMessage(rest);
    return apply(fresh, places, wrapAround ? tr("Rotate notes") : tr("Move notes"));
}

bool NoteGrid::shift(int stepOffset, int pitchOffset)
{
    return moveMarked(stepOffset, pitchOffset, false);
}

bool NoteGrid::rotate(int stepOffset)
{
    return moveMarked(stepOffset, 0, true);
}

void NoteGrid::setMarker(double step)
{
    if (step == m_marker) return;
    m_marker = step;
    update();
}

void NoteGrid::setSecondaryMarkers(std::vector<double> steps)
{
    if (steps == m_secondaryMarkers) return;
    m_secondaryMarkers = std::move(steps);
    update();
}

int NoteGrid::selection() const
{
    if (m_selectionStep < 0) return -1;
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        if (m_pattern.notes[i].step == m_selectionStep && m_pattern.notes[i].height == m_selectionPitch)
            return static_cast<int>(i);
    return -1;
}

bool NoteGrid::deleteSelection()
{
    const int slot = selection();
    if (slot < 0 || m_drag != Drag::None) return false;
    m_moveValid = false;
    m_message.clear();
    if (m_markers.size() > 1)
    {
        Pattern fresh = m_pattern;
        if (!deleteNotes(fresh, m_markers)) return false;
        apply(fresh, {}, tr("Delete notes"));
        return true;
    }
    m_pattern.notes.erase(m_pattern.notes.begin() + slot);
    sanitizeStrokes(m_pattern);  // a chord without notes no longer has a deviation (S-W4 a)
    m_selectionStep = m_selectionPitch = -1;
    m_markers.clear();
    update();
    Q_EMIT selectionChanged();
    Q_EMIT changed(m_pattern, tr("Delete note"));
    return true;
}

int NoteGrid::rollXMax() const
{
    return std::max(0, steps() * stepWidth() - viewWidth());
}

int NoteGrid::rollYMax() const
{
    return std::max(0, kPitchCount * rowHeight() - viewHeight());
}

void NoteGrid::setScroll(int x, int y)
{
    const int newX = std::clamp(x, 0, rollXMax());
    const int newY = std::clamp(y, 0, rollYMax());
    if (newX == m_rollX && newY == m_rollY) return;
    m_rollX = newX;
    m_rollY = newY;
    update();
}

void NoteGrid::showPitch(int height)
{
    setScroll(m_rollX, (kPitchMax - height) * rowHeight() + rowHeight() / 2 - viewHeight() / 2);
}

int NoteGrid::stepAt(int x) const
{
    if (x < kKeyboardWidth) return -1;
    const int step = (x - kKeyboardWidth + m_rollX) / stepWidth();
    return step < steps() ? step : -1;
}

int NoteGrid::pitchAt(int y) const
{
    if (y < gridTop() || y >= loudnessTop()) return -1;
    const int height = kPitchMax - (y - gridTop() + m_rollY) / rowHeight();
    return height >= kPitchMin && height <= kPitchMax ? height : -1;
}

int NoteGrid::noteAt(QPoint place) const
{
    const int step = stepAt(place.x());
    const int height = pitchAt(place.y());
    if (step < 0 || height < 0) return -1;
    for (int i = static_cast<int>(m_pattern.notes.size()) - 1; i >= 0; --i)
    {
        const Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
        if (note.height == height && step >= note.step && step < note.step + note.length && !covered(note)) return i;
    }
    return -1;
}

bool NoteGrid::occupied(int step, int height, int except) const
{
    for (int i = 0; i < static_cast<int>(m_pattern.notes.size()); ++i)
    {
        const Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
        if (i != except && note.step == step && note.height == height) return true;
    }
    return false;
}

void NoteGrid::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QPalette pal = palette();
    const QColor reason = pal.color(QPalette::Base);
    const QColor text = pal.color(QPalette::Text);
    const QColor on = pal.color(QPalette::Highlight);
    p.fillRect(rect(), reason);
    QColor soft = text;
    soft.setAlpha(130);
    const int number = steps();
    const int perBar = m_beats * m_perBeat;
    const int top = gridTop();  // since S-W14 a, with strings the Strum lane lies above it
    const int bottom = loudnessTop();
    const QRect field(kKeyboardWidth, top, viewWidth(), bottom - top);
    const int right = std::min(width(), xFromStep(number));

    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));

    // --- the rows of the pitches: those of the black keys set off, every C with a line
    p.setClipRect(field);
    for (int height = kPitchMin; height <= kPitchMax; ++height)
    {
        const int y = yOfPitch(height);
        if (y + rowHeight() < top || y > bottom) continue;
        if (blackKey(height))
        {
            QColor dark = text;
            dark.setAlpha(22);
            p.fillRect(QRect(kKeyboardWidth, y, right - kKeyboardWidth, rowHeight()), dark);
        }
        if (!keySoundsHere(height))
        {
            // 34m-9 (NT1 a): a key the core does not play, hatched
            QColor divider = text;
            divider.setAlpha(45);
            p.fillRect(QRect(kKeyboardWidth, y, right - kKeyboardWidth, rowHeight()), QBrush(divider, Qt::BDiagPattern));
        }
        if (height % 12 == 0)
        {
            QColor line = text;
            line.setAlpha(70);
            p.setPen(line);
            p.drawLine(kKeyboardWidth, y + rowHeight() - 1, right, y + rowHeight() - 1);
        }
    }
    // --- the steps: every beat stronger, every bar strongest
    for (int i = 0; i <= number; ++i)
    {
        const int x = xFromStep(i);
        if (x < kKeyboardWidth || x > width()) continue;
        QColor line = text;
        line.setAlpha(i % perBar == 0 ? 110 : i % m_perBeat == 0 ? 55 : 22);
        p.setPen(line);
        p.drawLine(x, top, x, bottom);
    }
    // --- the notes: as strong as they are loud; the selected one with a border
    const int selected = selection();
    // Stage 23f: with strings every note carries the number of its string (S-U2 a, C–E)
    const bool withStrings = m_strings.isStringInstrument();
    std::vector<Handle> allGrips;
    std::vector<StrokePlan> allStrokes;
    plane(&allGrips, &allStrokes);
    const Slurs slurred = slurs();  // 34m-10h-4 (XB2 a)
    const bool colored = voicesColored();      // 31g
    const bool manuals = hasTwoManuals();    // S304
    drawHidden(p);
    p.setFont(tiny);
    for (int i = 0; i < static_cast<int>(m_pattern.notes.size()); ++i)
    {
        const Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
        if (covered(note)) continue;
        // I (stage 24e): shifted by the Strum offset
        const int offset = offsetPixels(allStrokes[static_cast<std::size_t>(i)].offsetMs);
        QRect r(xFromStep(note.step) + 1 + offset, yOfPitch(note.height) + 1,
                note.length * stepWidth() - 1, rowHeight() - 2);
        if (m_bow) r.setLeft(r.left() + bowOffset(i));  // 36-8f: a broken chord
        const Handle& handleWidth = allGrips[static_cast<std::size_t>(i)];
        const bool notGrabbable = withStrings && !handleWidth.playable;
        // 34m-10f-6c: the supply runs out at this note — red (AZ1-S a)
        QColor color = notGrabbable || lungsEmptyAt(i) ? QColor(226, 75, 74) : m_pattern.muted ? text : colored ? voiceColor(note.voice) : on;
        // with colours per voice a soft note is less pale, otherwise they could not be told apart (31g)
        color.setAlphaF(m_pattern.muted ? 0.2 + 0.25 * note.loudness : colored ? 0.6 + 0.4 * note.loudness : 0.4 + 0.6 * note.loudness);
        // marked notes have a border (the selected one is among them)
        p.setPen(i == selected || isMarked(note) ? QPen(text, m_markers.size() > 1 ? 1.6 : 1.0) : Qt::NoPen);
        p.setBrush(color);
        // 34m-10f-6b (AZ1-S a): if a breath mark shortens the note, the shortened part is dashed — the note stays
        // 34m-10f-6c: likewise the silent rest after the supply has run out
        if (const double breathEnd = m_breathes ? std::min(breathEndOf(i), lungsEndOf(i)) : noteStart(note) + noteDuration(note);
            breathEnd < noteStart(note) + noteDuration(note) - 1e-9)
        {
            const int cut = kKeyboardWidth + static_cast<int>(std::lround(breathEnd * m_stepWidth)) - m_rollX + offset;
            QRect soundingRect = r;
            soundingRect.setRight(std::max(r.left(), cut));
            p.drawRoundedRect(soundingRect, 2, 2);
            QColor divider = color;
            divider.setAlpha(200);
            p.setPen(QPen(divider, 1.0, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRect(QPoint(cut, r.top()), r.bottomRight()), 2, 2);
        }
        else if (manuals && !registerOn(i))
        {
            // S304 (sketch approved, Patrik): no register of its manual is on — dashed, the note stays silent
            QColor divider = color;
            divider.setAlpha(230);
            if (!isMarked(note)) p.setPen(QPen(divider, 1.2, Qt::DashLine));
            QColor tint = color;
            tint.setAlpha(isMarked(note) ? 70 : 25);
            p.setBrush(tint);
            p.drawRoundedRect(r, 2, 2);
        }
        else
            p.drawRoundedRect(r, 2, 2);
        if (manuals && (note.articulations & kUpperManual) != 0)
        {
            const bool soundingRect = registerOn(i);
            const QColor bright = soundingRect ? pal.color(QPalette::HighlightedText) : text;
            if (soundingRect)
            {
                p.setPen(QPen(bright, 1.2));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(1, 1, -2, -2), 2, 2);
            }
            p.setPen(bright);
            p.drawText(r.adjusted(5, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("U"));
        }
        // 31g: from the ninth voice on, a strip on the left
        if (colored && voiceWithStrip(note.voice))
            p.fillRect(QRect(r.left(), r.top(), std::clamp(static_cast<int>(r.width()) / 3, 1, 3), r.height()), text);
        // GS-5-3 (GS15 a): not playable under the diagram at its start — outlined in red with "!"; likewise (34m-9, NT1 a)
        // a note on a key the core does not play
        if (!pedalPlayable(i) || !keySoundsHere(note.height))
        {
            p.setPen(QPen(QColor(226, 75, 74), 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, 2, 2);
            p.drawText(r.adjusted(2, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("!"));
        }
        if (!withStrings && m_blownWays != 0)
        {
            // 34m-8 / 34m-10h-4 (sketches S271, S296): the abbreviations of a blown note; if it does not slur, a red
            // "!" before them
            const auto slot = static_cast<std::size_t>(i);
            const bool notSlurred = slot < slurred.obstacle.size() && slurred.obstacle[slot] != SlurObstacle::Nothing;
            if (notSlurred || (m_trills && !trillSounds(note)))  // 37-8e: likewise a trill to a key that is not there
            {
                p.setPen(QPen(QColor(226, 75, 74), 1.6));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r, 2, 2);
                QFont bold = tiny;
                bold.setBold(true);
                bold.setPointSizeF(tiny.pointSizeF() + 2.0);
                p.setFont(bold);
                p.drawText(QRect(r.left() - 12, r.top() - 4, 10, r.height() + 8), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("!"));
                p.setFont(tiny);
            }
            Note shown = note;  // 38-8: without what the instrument does not read
            shown.articulations &= m_blownWays | ~(kBlown | kReedArticulations);
            if (!m_trills) shown.trill = {};
            if (const QString abbreviation = reedAbbreviation(shown, !notSlurred); !abbreviation.isEmpty())
            {
                p.setPen(pal.color(QPalette::HighlightedText));
                p.drawText(r.adjusted(!keySoundsHere(note.height) ? 10 : 5, -1, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, abbreviation);
            }
        }
        if (m_bow) drawBowSigns(p, i, r, pal.color(QPalette::HighlightedText));  // 36-8f
        if (!withStrings) continue;
        if (notGrabbable)
        {
            // E: cannot be fretted — hatched in red
            p.setPen(Qt::NoPen);
            p.setBrush(QBrush(QColor(255, 255, 255, 70), Qt::BDiagPattern));  // translucent: the text stays readable
            p.drawRoundedRect(r, 2, 2);
        }
        // D: set by the user (and played there) — a pin before the number
        const bool needle = handleWidth.playable && note.stringIndex >= 0 && note.stringIndex == handleWidth.stringIndex;
        int left = r.left() + 3;
        const QColor textColor = notGrabbable ? QColor(Qt::white) : pal.color(QPalette::HighlightedText);
        if (needle && r.width() >= 14)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(textColor);
            p.drawEllipse(QPoint(left + 2, r.top() + 4), 2, 2);
            p.setPen(QPen(textColor, 1.2));
            p.drawLine(left + 2, r.top() + 5, left + 2, r.bottom() - 1);
            left += 7;
        }
        const QString numberText = QString::number(stringNumber(m_strings, handleWidth.stringIndex));
        QString character = !notGrabbable ? numberText : r.width() >= 20 ? QStringLiteral("! ") + numberText : QStringLiteral("!");
        // K (stage 24e): the articulations after the number — what does not fit is cut off by the bar
        if (const QString abbreviation = articulationAbbreviation(note.articulations); !abbreviation.isEmpty())
            character += QLatin1Char(' ') + abbreviation;
        // A–D (stage 26d, S-L3 a): H or P depending on the direction, SL, ↗ with the amount of the bend
        if ((note.articulations & kLegato) != 0)
            character += handleWidth.previous < 0 ? QStringLiteral(" H/P")
                       : note.height >= m_pattern.notes[static_cast<std::size_t>(handleWidth.previous)].height ? QStringLiteral(" H")
                                                                                                     : QStringLiteral(" P");
        if ((note.articulations & kSlide) != 0) character += QStringLiteral(" SL");
        if (!note.bend.empty()) character += QString::fromUtf8(" ↗") + bendText(bendHeight(note.bend));
        p.setPen(textColor);
        p.drawText(QRect(left, r.top(), std::max(0, r.right() - left), r.height()), Qt::AlignLeft | Qt::AlignVCenter, character);
        // E: connected, but without a previous note on the string — it is struck normally: a red "!" before it
        if (handleWidth.connectionMissing)
        {
            p.setPen(QColor(226, 75, 74));
            p.drawText(QRect(r.left() - 10, r.top() - 2, 9, r.height() + 4), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("!"));
        }
        // D: the bend as a curve in the note up to the row of the tone reached, the target dashed
        if (!note.bend.empty())
        {
            const double center = yOfPitch(note.height) + rowHeight() / 2.0;
            const double target = center - bendHeight(note.bend) * rowHeight();
            QColor curve = text;
            curve.setAlpha(220);
            p.setPen(QPen(curve, 1.0, Qt::DashLine));
            p.drawLine(QPointF(r.left(), target), QPointF(r.right(), target));
            QPolygonF line;
            for (int k = 0; k <= 24; ++k)
            {
                const double t = k / 24.0;
                line << QPointF(r.left() + t * r.width(), center - bendAt(note.bend, t) * rowHeight());
            }
            p.setPen(QPen(curve, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(line);
            p.drawText(QRectF(r.right() - 40, target - rowHeight(), 40, rowHeight()), Qt::AlignRight | Qt::AlignBottom,
                       bendText(bendHeight(note.bend)));
        }
    }
    // 34m-10h-4 (XB2 a): the arcs and lines of slurred blown notes
    {
        QColor slurColor = text;
        slurColor.setAlpha(220);
        drawSlurs(p, slurred, slurColor);
        if (m_bow) drawBowSlursAndTurns(p, slurColor);  // 36-8f
    }
    // A–C (stage 26d, S-L3 a): coming from the previous note on the same string — hammer-on and pull-off
    // as an arc with h or p, a slide as a slanted line with an arrow
    if (withStrings)
    {
        QColor slurColor = text;
        slurColor.setAlpha(200);
        for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        {
            const Note& note = m_pattern.notes[i];
            const int previous = allGrips[i].previous;
            if (previous < 0 || (note.articulations & kConnected) == 0) continue;
            const Note& before = m_pattern.notes[static_cast<std::size_t>(previous)];
            if (covered(note) || covered(before)) continue;
            const QPointF from(xFromStep(before.step) + offsetPixels(allStrokes[static_cast<std::size_t>(previous)].offsetMs) +
                                  before.length * stepWidth(),
                              yOfPitch(before.height) + rowHeight() / 2.0);
            const QPointF to(xFromStep(note.step) + offsetPixels(allStrokes[i].offsetMs) + 1,
                               yOfPitch(note.height) + rowHeight() / 2.0);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(slurColor, 1.4));
            if ((note.articulations & kSlide) != 0)
            {
                p.drawLine(from, to);
                const double angle = std::atan2(to.y() - from.y(), to.x() - from.x());
                const QPointF peak[3] = {to, to - QPointF(std::cos(angle - 0.45), std::sin(angle - 0.45)) * 6.0,
                                           to - QPointF(std::cos(angle + 0.45), std::sin(angle + 0.45)) * 6.0};
                p.setBrush(slurColor);
                p.drawPolygon(peak, 3);
                p.setBrush(Qt::NoBrush);
                continue;
            }
            // the arc above both notes, from the top edge of the previous one to the top edge of the target note
            const QPointF a(from.x() - 4, from.y() - rowHeight() / 2.0);
            const QPointF b(to.x() + 4, to.y() - rowHeight() / 2.0);
            const double high = std::min(a.y(), b.y()) - 9.0;
            QPainterPath filePath(a);
            filePath.cubicTo(QPointF(a.x(), high), QPointF(b.x(), high), b);
            p.drawPath(filePath);
            p.setPen(slurColor);
            p.drawText(QRectF((a.x() + b.x()) / 2.0 - 8, high - 13, 16, 12), Qt::AlignCenter,
                       note.height >= before.height ? QStringLiteral("h") : QStringLiteral("p"));
        }
    }
    // I (stage 24e): per chord a fine line through the onsets, in stroke order;
    // the dot sits at the note struck first
    if (withStrings)
    {
        QColor divider = text;
        divider.setAlpha(170);
        std::vector<std::size_t> sequence(m_pattern.notes.size());
        std::iota(sequence.begin(), sequence.end(), std::size_t{0});
        std::stable_sort(sequence.begin(), sequence.end(), [&](std::size_t a, std::size_t b) {
            const Note& x = m_pattern.notes[a];
            const Note& y = m_pattern.notes[b];
            if (x.step != y.step) return x.step < y.step;
            return allStrokes[a].offsetMs < allStrokes[b].offsetMs;
        });
        for (std::size_t k = 0; k < sequence.size();)
        {
            std::size_t end = k + 1;
            const int step = m_pattern.notes[sequence[k]].step;
            while (end < sequence.size() && m_pattern.notes[sequence[end]].step == step) ++end;
            if (end - k > 1)
            {
                QPolygon line;
                for (std::size_t j = k; j < end; ++j)
                {
                    const Note& note = m_pattern.notes[sequence[j]];
                    line << QPoint(xFromStep(note.step) + 1 + offsetPixels(allStrokes[sequence[j]].offsetMs),
                                    yOfPitch(note.height) + rowHeight() / 2);
                }
                p.setPen(QPen(divider, 1.0));
                p.setBrush(Qt::NoBrush);
                p.drawPolyline(line);
                p.setPen(Qt::NoPen);
                p.setBrush(divider);
                p.drawEllipse(line.front(), 2, 2);
            }
            k = end;
        }
    }
    p.setFont(font());
    p.setBrush(Qt::NoBrush);
    // --- the frame that marks notes
    if (m_drag == Drag::Frame && !m_frame.isEmpty())
    {
        QColor area = on;
        p.setPen(QPen(area, 1.0, Qt::DashLine));
        area.setAlpha(40);
        p.setBrush(area);
        p.drawRect(m_frame);
        p.setBrush(Qt::NoBrush);
    }
    // --- the playhead (B4 b): Play pattern starts there — green
    {
        const int x = xFromStep(m_playhead);
        if (x >= kKeyboardWidth && x <= width())
        {
            p.setPen(QPen(QColor(80, 200, 120), 1.2));
            p.drawLine(x, top, x, bottom);
        }
    }
    // --- the insertion marker: Ctrl+V lands there
    {
        const int x = xFromStep(m_pasteButton);
        if (x >= kKeyboardWidth && x <= width())
        {
            p.setPen(QPen(on.lighter(150), 1.4, Qt::DashLine));
            p.drawLine(x, top, x, bottom);
        }
    }

    // --- the keyboard
    p.setClipRect(QRect(0, top, kKeyboardWidth, bottom - top));
    p.setFont(tiny);
    for (int height = kPitchMin; height <= kPitchMax; ++height)
    {
        const int y = yOfPitch(height);
        if (y + rowHeight() < top || y > bottom) continue;
        const QRect key(0, y, kKeyboardWidth - 1, rowHeight());
        const bool black = blackKey(height);
        // 34m-9 (NT1 a): a silent key gray, one with a natural tone carries its number
        const bool soundingRect = keySoundsHere(height);
        p.fillRect(key, height == m_key ? on
                          : !soundingRect        ? (black ? QColor(105, 105, 108) : QColor(150, 150, 148))
                          : black        ? QColor(40, 40, 44)
                                           : QColor(232, 232, 228));
        p.setPen(QColor(120, 120, 120));
        p.drawLine(0, y + rowHeight() - 1, kKeyboardWidth - 1, y + rowHeight() - 1);
        int naturalTone = 0;
        for (const core_models::PlayableKey& t : m_playable)
            if (t.note == height) naturalTone = t.naturalTone;
        if (height % 12 == 0 || naturalTone > 0)
        {
            p.setPen(black && soundingRect ? QColor(232, 232, 228) : QColor(40, 40, 44));
            const QString name = naturalTone > 0 ? QStringLiteral("%1 (%2)").arg(toneName(height)).arg(naturalTone) : toneName(height);
            p.drawText(key.adjusted(4, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter, name);
        }
    }
    // B (stage 23f): a dot on the keys of the open strings — with a capo the sounding tone
    if (withStrings)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(186, 117, 23));
        for (const int empty : m_strings.openNote)
        {
            const int y = yOfPitch(empty + m_strings.capo);
            p.drawEllipse(QPoint(kKeyboardWidth - 8, y + rowHeight() / 2), 3, 3);
        }
        p.setBrush(Qt::NoBrush);
    }

    // --- the header: the bars
    p.setClipRect(QRect(kKeyboardWidth, 0, viewWidth(), kHeaderHeight));
    p.setPen(soft);
    for (int bar = 0; bar < m_pattern.bars; ++bar)
        p.drawText(QRect(xFromStep(bar * perBar) + 3, 0, 80, kHeaderHeight), Qt::AlignLeft | Qt::AlignVCenter,
                   tr("Bar %1").arg(bar + 1));
    {
        // the playhead in the header: a green flag (B4 b)
        const int x = xFromStep(m_playhead);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(80, 200, 120));
        const QPoint flag[3] = {QPoint(x, 1), QPoint(x + 8, 5), QPoint(x, 9)};
        p.drawPolygon(flag, 3);
        p.setBrush(Qt::NoBrush);
    }
    {
        // the insertion marker in the header: a small triangle
        const int x = xFromStep(m_pasteButton);
        p.setPen(Qt::NoPen);
        p.setBrush(on.lighter(150));
        const QPoint peak[3] = {QPoint(x - 4, 1), QPoint(x + 4, 1), QPoint(x, 7)};
        p.drawPolygon(peak, 3);
        p.setBrush(Qt::NoBrush);
    }

    // --- at the bottom: the volume per note, at its onset
    p.setClipRect(QRect(kKeyboardWidth, bottom, viewWidth(), kLoudnessHeight));
    p.setPen(soft);
    p.drawLine(kKeyboardWidth, bottom, width(), bottom);
    p.setPen(Qt::NoPen);
    // 31g: if several voices start at one step, they share its width — on top of each other their colours
    // would give one that belongs to none of them. Per step one bit per voice, "none" last.
    const auto bitOf = [](const Note& note) { return note.voice > 0 ? note.voice - 1 : kVoicesMax; };
    std::vector<unsigned> voicesAt(colored ? static_cast<std::size_t>(std::max(0, steps())) : 0, 0U);
    for (const Note& note : m_pattern.notes)
        if (note.step >= 0 && static_cast<std::size_t>(note.step) < voicesAt.size() && !covered(note))
            voicesAt[static_cast<std::size_t>(note.step)] |= 1U << bitOf(note);
    for (int i = 0; i < static_cast<int>(m_pattern.notes.size()); ++i)
    {
        const Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
        if (covered(note)) continue;
        int left = 0;
        int wide = stepWidth() - 5;
        if (note.step >= 0 && static_cast<std::size_t>(note.step) < voicesAt.size())
        {
            const unsigned all = voicesAt[static_cast<std::size_t>(note.step)];
            const int number = std::popcount(all);
            const int slot = std::popcount(all & ((1U << bitOf(note)) - 1U));
            left = wide * slot / number;
            wide = std::max(1, wide * (slot + 1) / number - left);
        }
        const int high = std::max(2, static_cast<int>(note.loudness * (kLoudnessHeight - 6) + 0.5));
        QColor color = colored ? voiceColor(note.voice) : on;
        if (i != selected) color.setAlpha(150);
        p.setBrush(color);
        p.drawRect(QRect(xFromStep(note.step) + 2 + left, bottom + kLoudnessHeight - 1 - high, wide, high));
    }
    p.setClipping(false);
    p.setFont(font());
    p.setPen(soft);
    p.setFont(tiny);
    // (the keyboard column is narrow: "Note volume" does not fit in)
    p.drawText(QRect(2, bottom, kKeyboardWidth - 4, kLoudnessHeight), Qt::AlignLeft | Qt::AlignVCenter, tr("Note\nvol."));

    // --- J (stage 24e, S-W14 a, S-W15 a): the Strum lane between the bars and the notes —
    // at every step at which a note starts, the direction
    if (withStrings)
    {
        const int strumY = strumTop();
        p.setPen(soft);
        p.drawLine(0, strumY, width(), strumY);  // set off against the row of bars
        p.drawLine(0, strumY + kStrumHeight - 1, width(), strumY + kStrumHeight - 1);
        p.drawText(QRect(2, strumY, kKeyboardWidth - 4, kStrumHeight), Qt::AlignLeft | Qt::AlignVCenter, tr("Strum"));
        p.setClipRect(QRect(kKeyboardWidth, strumY, viewWidth(), kStrumHeight));
        // per step: how many notes are struck, the direction of the first one, whether there are only taps
        std::vector<int> countPer(static_cast<std::size_t>(std::max(0, number)), 0);
        std::vector<Direction> directionPer(countPer.size(), Direction::Down);
        std::vector<char> tappedOnly(countPer.size(), 1);
        for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        {
            const int s = m_pattern.notes[i].step;
            if (s < 0 || s >= number) continue;
            if (countPer[static_cast<std::size_t>(s)]++ == 0) directionPer[static_cast<std::size_t>(s)] = allStrokes[i].direction;
            if ((m_pattern.notes[i].articulations & kTapping) == 0) tappedOnly[static_cast<std::size_t>(s)] = 0;
        }
        QFont arrow = font();
        arrow.setBold(true);
        p.setFont(arrow);
        for (int s = 0; s < number; ++s)
        {
            const int count = countPer[static_cast<std::size_t>(s)];
            if (count == 0) continue;
            const QRect cell(xFromStep(s), strumY + 1, stepWidth(), kStrumHeight - 1);
            if (cell.right() < kKeyboardWidth || cell.left() > width()) continue;
            const Stroke* entry = strokeAt(m_pattern, s);
            const QColor color = entry != nullptr ? on : soft;
            // a tapped tone has no direction (§5o): "T"; otherwise the arrow, for a single note as well
            const QString character = tappedOnly[static_cast<std::size_t>(s)] != 0 ? QStringLiteral("T")
                                    : count > 1 && entry != nullptr && entry->kind == StrokeKind::Together
                                        ? QString::fromUtf8("≡")
                                    : directionPer[static_cast<std::size_t>(s)] == Direction::Up ? QString::fromUtf8("↑")
                                                                                               : QString::fromUtf8("↓");
            p.setPen(color);
            p.drawText(cell, Qt::AlignCenter, character);
            if (entry != nullptr)
            {
                // the pin: set by you (like D at the notes)
                p.setPen(Qt::NoPen);
                p.setBrush(color);
                p.drawEllipse(QPoint(cell.right() - 2, cell.top() + 3), 2, 2);
                p.setPen(QPen(color, 1.0));
                p.drawLine(cell.right() - 2, cell.top() + 4, cell.right() - 2, cell.top() + 8);
            }
        }
        p.setBrush(Qt::NoBrush);
        p.setClipping(false);
        p.setFont(font());
    }
    drawBowLane(p);  // 36-8f: in the place of the Strum lane
    // --- Stage 28d (sketch §1a): the lanes over time below the Strum lane
    drawLanes(p);
    p.setFont(font());
    // --- A, B (stage 26c, S-T5 a): the tab lines between the lanes and the notes
    if (withStrings && tabHeight() > 0) drawTab(p, allGrips, allStrokes);
    // --- 34m-10f-6b (AZ1-S a): the Breath marks lane directly above the notes; 6c: the Lungs lane at the very bottom
    drawBreath(p);
    drawLungs(p);

    // --- W8 a (S130): the positions of the softer clips of the same loop in the composer, paler
    p.setPen(QPen(QColor(255, 90, 70, 120), 2.0));
    for (const double beside : m_secondaryMarkers)
    {
        if (beside < 0.0 || beside >= number) continue;
        const int x = kKeyboardWidth + static_cast<int>(beside * stepWidth()) - m_rollX;
        if (x >= kKeyboardWidth) p.drawLine(x, 0, x, height());
    }
    // --- the playback marker
    if (m_marker >= 0.0 && m_marker < number)
    {
        const int x = kKeyboardWidth + static_cast<int>(m_marker * stepWidth()) - m_rollX;
        if (x >= kKeyboardWidth)
        {
            p.setPen(QPen(QColor(255, 90, 70), 2.0));
            p.drawLine(x, 0, x, height());
        }
    }
}

void NoteGrid::dragAt(QPoint place)
{
    const int number = steps();
    if (number <= 0) return;
    if (m_drag == Drag::Breath)
    {
        // 34m-10f-6b: the mark follows the mouse (to the step, freely with Alt); never onto another one
        std::vector<lumi::loop::BreathMark>& breath = m_pattern.timeLanes.breath;
        if (m_breathIndex < 0 || m_breathIndex >= static_cast<int>(breath.size())) return;
        const double position = std::clamp(positionAt(place.x(), (QGuiApplication::keyboardModifiers() & Qt::AltModifier) != 0), 0.0,
                                         static_cast<double>(number) - 1e-6);
        for (int i = 0; i < static_cast<int>(breath.size()); ++i)
            if (i != m_breathIndex && breath[static_cast<std::size_t>(i)].position == position) return;
        breath[static_cast<std::size_t>(m_breathIndex)].position = position;
        update();
        return;
    }
    if (m_drag == Drag::TabString)
    {
        // Stage 26c: the string under the mouse — it is only set on release
        const int y = std::clamp(place.y(), tabTop() + kTabMargin, tabTop() + tabHeight() - kTabMargin - 1);
        if (const int position = tabStringAt(y); position >= 0 && position != m_tabTarget)
        {
            m_tabTarget = position;
            update();
        }
        return;
    }
    const int rawStep = std::clamp(floorDivide(place.x() - kKeyboardWidth + m_rollX, stepWidth()), 0, number - 1);
    if (m_drag == Drag::Loudness)
    {
        const int step = stepAt(place.x());
        if (step < 0) return;
        const double height = 1.0 - static_cast<double>(place.y() - loudnessTop() - 3) / (kLoudnessHeight - 6);
        const double loudness = std::clamp(std::round(height * 100.0) / 100.0, kVolumeMin, 1.0);
        // the selected note if it starts here — otherwise all that start here
        const int selected = selection();
        const bool selectedOnly =
            selected >= 0 && m_pattern.notes[static_cast<std::size_t>(selected)].step == step;
        for (int i = 0; i < static_cast<int>(m_pattern.notes.size()); ++i)
        {
            Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
            if (note.step == step && (!selectedOnly || i == selected) && !covered(note)) note.loudness = loudness;
        }
        update();
        return;
    }
    if (m_drag == Drag::Frame)
    {
        // what the frame touches — with Ctrl in addition to what was already marked
        m_frame = QRect(m_frameStart, place).normalized();
        std::vector<NotePlace> places = m_markersBefore;
        for (const Note& note : m_pattern.notes)
        {
            const QRect r(xFromStep(note.step), yOfPitch(note.height), note.length * stepWidth(), rowHeight());
            if (r.intersects(m_frame)) places.push_back({note.step, note.height});
        }
        mark(places);
        // B3 a: the time span of the frame, rounded to steps — with Ctrl extended by the previous one
        {
            const int number = steps();
            int from = std::clamp(stepUnder(m_frame.left() + stepWidth() / 2), 0, number);
            int to = std::clamp(stepUnder(m_frame.right() + stepWidth() / 2), 0, number);
            if (to <= from) to = std::min(number, from + 1);
            if (m_timeSpanBefore)
            {
                from = std::min(from, m_timeSpanBefore->first);
                to = std::max(to, m_timeSpanBefore->second);
            }
            m_timeSpan = std::pair<int, int>{from, to};
            m_timeSpanMarkers = m_markers;
        }
        update();
        return;
    }
    if (m_drag == Drag::Group)
    {
        // All marked ones by the same steps and semitones. If there is no room there for one of
        // them any more (an edge), the group stays at the last position where there was room.
        const NotePlace dragged{m_selectionStep, m_selectionPitch};
        const auto nr = std::find(m_markers.begin(), m_markers.end(), dragged) - m_markers.begin();
        const auto attempts = [this, number](int stepOffset, int pitchOffset) {
            Pattern probe = m_beforeDrag;
            std::vector<NotePlace> places = m_markersBefore;
            if ((stepOffset != 0 || pitchOffset != 0) && !shiftNotes(probe, places, stepOffset, pitchOffset, number)) return false;
            if (!hiddenStay(m_beforeDrag, probe)) return false;  // 31g: a hidden one lies there
            m_pattern = std::move(probe);
            m_markers = std::move(places);
            return true;
        };
        const int stepOffset = stepUnder(place.x()) - m_grabPosition;
        const int pitchOffset = pitchUnder(place.y()) - m_grabPitch;
        if (attempts(stepOffset, pitchOffset))
        {
            m_goodStep = stepOffset;
            m_goodPitch = pitchOffset;
        }
        else
            (void)attempts(m_goodStep, m_goodPitch);
        // the grabbed note stays the selected one
        if (nr < static_cast<std::ptrdiff_t>(m_markers.size()))
        {
            m_selectionStep = m_markers[static_cast<std::size_t>(nr)].step;
            m_selectionPitch = m_markers[static_cast<std::size_t>(nr)].height;
        }
        update();
        return;
    }
    const int slot = selection();
    if (slot < 0) return;
    Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    if (m_drag == Drag::Length)
    {
        note.length = std::clamp(rawStep - note.step + 1, 1, number - note.step);
    }
    else if (m_drag == Drag::Move)
    {
        const int step = std::clamp(rawStep - m_grabStep, 0, number - note.length);
        const int height = std::clamp(kPitchMax - floorDivide(place.y() - gridTop() + m_rollY, rowHeight()), kPitchMin, kPitchMax);
        if (occupied(step, height, slot)) return;  // a note of this pitch already starts there
        note.step = step;
        note.height = height;
        m_selectionStep = step;
        m_selectionPitch = height;
        m_markers = {{step, height}};  // the marker moves with the note
        // the deviation of its chord moves along — computed from the state before the drag, so that it does not
        // stick to chords the note is merely dragged across (S-W4 a). During the drag nobody reorders the
        // notes: the slot is the same as before.
        if (static_cast<std::size_t>(slot) < m_beforeDrag.notes.size())
        {
            const Note& previous = m_beforeDrag.notes[static_cast<std::size_t>(slot)];
            carryStrokesAlong(m_pattern, m_beforeDrag, {{NotePlace{previous.step, previous.height}, step}});
        }
    }
    update();
}

void NoteGrid::mousePressEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::RightButton)
    {
        // With "Right-click deletes" checked, the right click deletes the note under it at once.
        // Otherwise — and on one of several marked ones or a free position — the menu opens
        // (`contextMenuEvent`); a single note is marked for this so that "Delete" hits it.
        m_rightClickDeleted = false;
        const int slot = noteAt(place);
        if (slot < 0 || m_drag != Drag::None) return;
        const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
        if (m_markers.size() > 1 && isMarked(note)) return;
        if (!m_rightClickDeletes)
        {
            mark({{note.step, note.height}});
            return;
        }
        m_selectionStep = note.step;
        m_selectionPitch = note.height;
        m_markers = {{note.step, note.height}};
        m_rightClickDeleted = deleteSelection();
        return;
    }
    if (event->button() != Qt::LeftButton) return;
    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;
    const bool ctrl = (event->modifiers() & Qt::ControlModifier) != 0;
    m_clickCollects = false;
    if (place.y() < kHeaderHeight)
    {
        // the row of bars (B4 b): a click sets the playhead, Shift+click the insertion marker
        if (place.x() < kKeyboardWidth) return;
        if (shift)
            setInsertMarker(std::clamp(stepUnder(place.x() + stepWidth() / 2), 0, steps()));
        else
        {
            const int step = std::clamp(stepUnder(place.x()), 0, std::max(0, steps() - 1));
            if (step == m_playhead)
                Q_EMIT playheadSelected(m_playhead);  // the same step once more: jump there again
            else
                setPlayhead(step);
        }
        return;
    }
    // J (stage 24e, S-W14 a): a click into the Strum lane advances the stroke at this step
    if (place.y() < lanesTop())
    {
        if (m_bow)
            (void)toggleBowStroke(bowStrokeAt(place));  // 36-8f
        else if (const int step = stepAt(place.x()); step >= 0)
            (void)toggleStroke(step);
        return;
    }
    // Stage 28d: grab a point in a lane over time — or set one and keep dragging
    if (place.y() < tabTop())
    {
        const int nr = laneAt(place.y());
        if (nr < 0 || place.x() < kKeyboardWidth) return;
        if (visibleLanes()[static_cast<std::size_t>(nr)].pedals)
        {
            askPedals(pedalPositionAt(place.x()));  // GS-5-3 (GS15 a): the window at this change or step
            return;
        }
        const bool free = (event->modifiers() & Qt::AltModifier) != 0;
        m_laneDrag = visibleLanes()[static_cast<std::size_t>(nr)];
        m_beforeDrag = m_pattern;
        m_laneIndex = lanePointAt(nr, place);
        m_new = m_laneIndex < 0;
        m_drag = Drag::LanePoint;
        if (!m_new)
        {
            const std::vector<lumi::loop::LanePoint>& points = *pointsOf(m_pattern, m_laneDrag);
            const auto i = static_cast<std::size_t>(m_laneIndex);
            const bool jump = (i > 0 && points[i - 1].position == points[i].position) ||
                                (i + 1 < points.size() && points[i + 1].position == points[i].position);
            // §4q (SPT-2): Shift+click turns the point into a jump — the second handle is dragged right away
            if ((event->modifiers() & Qt::ShiftModifier) != 0 && !jump)
            {
                if (const int second = placeJump(m_laneDrag, m_laneIndex); second >= 0)
                {
                    m_laneIndex = second;
                    m_drag = Drag::LaneHandle;
                }
            }
            else if (jump)
                m_drag = Drag::LaneHandle;  // a handle of a jump only vertically
        }
        else if (const int divider = jumpLineAt(nr, place); divider >= 0)
        {
            m_new = false;
            m_laneIndex = divider;
            m_drag = Drag::LaneJump;  // the line of a jump: both points horizontally
        }
        else
            m_laneIndex = placeLanePoint(m_laneDrag, {positionAt(place.x(), free), valueAt(nr, place.y())});
        if (m_laneIndex < 0)
        {
            m_drag = Drag::None;
            return;  // behind the end of the pattern, or the lane is full
        }
        if (cursor().shape() != Qt::ClosedHandCursor && m_drag != Drag::LaneJump) setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
    // 34m-10f-6b (AZ1-S a): grab a mark in the Breath marks lane — or create one and keep dragging
    if (m_breathes && place.y() >= breathTop() && place.y() < gridTop())
    {
        if (place.x() < kKeyboardWidth) return;
        m_beforeDrag = m_pattern;
        m_breathIndex = breathMarkAt(place);
        m_new = m_breathIndex < 0;
        if (m_new)
        {
            const double position = positionAt(place.x(), (event->modifiers() & Qt::AltModifier) != 0);
            if (position < 0.0 || position >= steps()) return;
            std::vector<lumi::loop::BreathMark>& breath = m_pattern.timeLanes.breath;
            if (std::any_of(breath.begin(), breath.end(), [&](const lumi::loop::BreathMark& a) { return a.position == position; })) return;
            breath.push_back({position, kDefaultBreathDurationS, 1.0});
            m_breathIndex = static_cast<int>(breath.size()) - 1;
        }
        m_drag = Drag::Breath;
        setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
    // B (stage 26c, S-T5 a): the tab lines — grab a number (drag it to another line),
    // otherwise set the tab marker; on the left the name of the string plays the open one
    if (place.y() < gridTop())
    {
        const int position = tabStringAt(place.y());
        if (position < 0) return;
        if (place.x() < kKeyboardWidth)
        {
            Q_EMIT toneRequested(m_strings.openNote[static_cast<std::size_t>(position)] + m_strings.capo);
            return;
        }
        if (const int slot = tabNoteAt(place); slot >= 0)
        {
            const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
            m_selectionStep = note.step;
            m_selectionPitch = note.height;
            mark({{note.step, note.height}});
            setTabMarker(note.step, position);  // a typed number now changes its fret
            m_beforeDrag = m_pattern;
            m_new = false;
            m_tabTarget = position;
            m_drag = Drag::TabString;
            return;
        }
        if (const int step = stepAt(place.x()); step >= 0) setTabMarker(step, position);
        return;
    }
    if (shift && place.x() >= kKeyboardWidth && place.y() < loudnessTop())
    {
        // a frame: marks the notes it touches
        m_drag = Drag::Frame;
        m_new = false;
        m_frameStart = place;
        m_frame = {};
        m_beforeDrag = m_pattern;
        m_markersBefore = ctrl ? m_markers : std::vector<NotePlace>{};
        m_timeSpanBefore = ctrl ? timeSpan() : std::nullopt;
        mark(m_markersBefore);
        return;
    }
    if (ctrl && place.x() >= kKeyboardWidth && place.y() < loudnessTop())
    {
        // add or remove a note; nothing is set or dragged in the process
        if (const int slot = noteAt(place); slot >= 0)
        {
            const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
            toggleMark({note.step, note.height});
        }
        return;
    }
    if (place.y() >= loudnessTop())
    {
        if (place.x() < kKeyboardWidth) return;
        if (m_breathes && place.y() >= lungsTop()) return;  // 34m-10f-6c: the Lungs lane is display only
        m_drag = Drag::Loudness;
        m_new = false;
        m_beforeDrag = m_pattern;
        dragAt(place);
        return;
    }
    const int height = pitchAt(place.y());
    if (height < 0) return;
    if (place.x() < kKeyboardWidth)
    {
        m_key = height;  // it glows as long as the mouse button is held down
        update();
        Q_EMIT toneRequested(height);
        return;
    }
    const int step = stepAt(place.x());
    if (step < 0) return;
    m_beforeDrag = m_pattern;
    const int slot = noteAt(place);
    if (slot >= 0)
    {
        const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
        const bool edge = atEdge(note, place.x());
        const bool inGroup = m_markers.size() > 1 && isMarked(note);
        m_selectionStep = note.step;
        m_selectionPitch = note.height;
        m_new = false;
        m_grabStep = step - note.step;
        if (inGroup && !edge)
        {
            // one of several marked ones: the marks stay, the group can be dragged
            m_drag = Drag::Group;
            m_clickCollects = true;
            m_markersBefore = m_markers;
            m_grabPosition = stepUnder(place.x());
            m_grabPitch = pitchUnder(place.y());
            m_goodStep = 0;
            m_goodPitch = 0;
        }
        else
        {
            // the edge belongs to one note: afterwards only that one is marked
            m_markers = {{note.step, note.height}};
            m_drag = edge ? Drag::Length : Drag::Move;
        }
    }
    else
    {
        // a new note of one step; dragging on makes it longer
        if (occupied(step, height, -1))
        {
            reportHidden();  // 31g: no visible one starts here, so it is a hidden one
            return;
        }
        Note fresh{step, 1, height, 1.0};
        fresh.voice = voiceForNew();
        m_pattern.notes.push_back(fresh);
        m_selectionStep = step;
        m_selectionPitch = height;
        m_markers = {{step, height}};
        m_new = true;
        m_drag = Drag::Length;
    }
    m_moveValid = false;
    update();
    Q_EMIT selectionChanged();
}

void NoteGrid::mouseMoveEvent(QMouseEvent* event)
{
    if (isLaneDrag() && (event->buttons() & Qt::LeftButton))
        dragLanePoint(event->position().toPoint(), (event->modifiers() & Qt::AltModifier) != 0);
    else if (m_drag != Drag::None && (event->buttons() & Qt::LeftButton))
        dragAt(event->position().toPoint());
    else if (event->buttons() == Qt::NoButton)
        showCursor(event->position().toPoint());
}

void NoteGrid::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_key >= 0)
    {
        m_key = -1;
        update();
    }
    if (event->button() != Qt::LeftButton || m_drag == Drag::None) return;
    const Drag tension = m_drag;
    const bool collects = m_clickCollects;
    m_drag = Drag::None;
    m_clickCollects = false;
    if (tension == Drag::TabString)
    {
        // Stage 26c: dragged to another line — the same tone on that string
        const int slot = selection();
        const int target = m_tabTarget;
        m_tabTarget = -1;
        if (slot >= 0 && target >= 0 && target != grips()[static_cast<std::size_t>(slot)].stringIndex && placeOnString(slot, target))
            setTabMarker(m_selectionStep, target);
        update();
        return;
    }
    if (tension == Drag::Frame)
    {
        m_frame = {};  // marking does not change the pattern
        update();
        return;
    }
    if (tension == Drag::Breath)
    {
        // 34m-10f-6b: a breath mark set or dragged — one step for Undo, sanitized
        m_breathIndex = -1;
        sanitizeTimeLanes(m_pattern.timeLanes, steps());
        showCursor(event->position().toPoint());
        update();
        if (m_pattern != m_beforeDrag) reportLanes(m_new ? tr("Add breath mark") : tr("Move breath mark"));
        return;
    }
    if (tension == Drag::LanePoint || tension == Drag::LaneHandle || tension == Drag::LaneJump)
    {
        // Stage 28d: a point set or dragged — one step for Undo; sanitized (a jump with equal
        // values becomes a point, SV2 a)
        m_laneIndex = -1;
        sanitizeTimeLanes(m_pattern.timeLanes, steps());
        showCursor(event->position().toPoint());
        update();
        if (m_pattern != m_beforeDrag)
        {
            const std::size_t previous = pointsOf(m_beforeDrag, m_laneDrag) ? pointsOf(m_beforeDrag, m_laneDrag)->size() : 0;
            const std::size_t now = pointsOf(m_pattern, m_laneDrag) ? pointsOf(m_pattern, m_laneDrag)->size() : 0;
            reportLanes(m_new ? tr("Add lane point") : now > previous ? tr("Add jump") : tr("Move lane point"));
        }
        return;
    }
    if (m_pattern == m_beforeDrag)
    {
        // a click without dragging on one of several marked ones: only that one stays
        if (tension == Drag::Group && collects) mark({{m_selectionStep, m_selectionPitch}});
        return;
    }
    Q_EMIT selectionChanged();
    const QString what = m_new                       ? tr("Add note")
                        : tension == Drag::Length        ? tr("Change note length")
                        : tension == Drag::Move   ? tr("Move note")
                        : tension == Drag::Group        ? tr("Move notes")
                                                    : tr("Change note volume");
    Q_EMIT changed(m_pattern, what);
}

void NoteGrid::mouseDoubleClickEvent(QMouseEvent* event)
{
    // §4q (SPT-2): a double click on a point of a lane opens the field for its value
    const QPoint place = event->position().toPoint();
    // 34m-10f-6b: a double click on a breath mark asks for its duration
    if (event->button() == Qt::LeftButton && m_breathes && place.y() >= breathTop() && place.y() < gridTop())
    {
        if (const int character = breathMarkAt(place); character >= 0) askBreathDuration(character);
        return;
    }
    if (event->button() == Qt::LeftButton && place.y() >= lanesTop() && place.y() < tabTop())
    {
        if (const int nr = laneAt(place.y()); nr >= 0)
            if (const int point = lanePointAt(nr, place); point >= 0)
                askLaneValue(visibleLanes()[static_cast<std::size_t>(nr)], point);
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void NoteGrid::keyPressEvent(QKeyEvent* event)
{
    const Qt::KeyboardModifiers keys = event->modifiers() & ~Qt::KeypadModifier;
    const bool ctrlOnly = keys == Qt::ControlModifier;
    // B (stage 26c): a digit at the tab marker sets a fret there; if the second one follows
    // shortly after, it becomes two-digit (1, 2 → 12) — the way tabs are typed
    if (m_tabStep >= 0 && keys == Qt::NoModifier && event->key() >= Qt::Key_0 && event->key() <= Qt::Key_9)
    {
        const int digit = event->key() - Qt::Key_0;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const bool advance = m_tabDigit >= 0 && now - m_tabDigitTime <= kTabDigitMs && m_tabDigit * 10 + digit <= highestFret(m_strings);
        const int fret = advance ? m_tabDigit * 10 + digit : digit;
        (void)setFret(fret);
        m_tabDigit = advance ? -1 : digit;  // after two digits the next one starts a new fret
        m_tabDigitTime = now;
        return;
    }
    switch (event->key())
    {
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            if (deleteSelection()) return;
            break;
        case Qt::Key_C:
            if (ctrlOnly && copy()) return;
            break;
        case Qt::Key_X:
            if (ctrlOnly && cutOut()) return;
            break;
        case Qt::Key_V:
            if (ctrlOnly)
            {
                (void)paste();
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
        // 34m-10h-4 (XB2 a): L, T, S toggle Legato, Soft tongue, Slide on the marked blown notes
        // 36-8f (BO26 a): on a bowed instrument L, S, P for Legato, Slide, Pizzicato
        case Qt::Key_P:
            if (keys == Qt::NoModifier && bowKey(event->key())) return;
            break;
        case Qt::Key_L:
        case Qt::Key_T:
        case Qt::Key_S:
            if (keys == Qt::NoModifier && bowKey(event->key())) return;
            if (keys == Qt::NoModifier && m_slurs && !m_markers.empty())
            {
                (void)toggleArticulation(event->key() == Qt::Key_L ? kLegato : event->key() == Qt::Key_T ? kSoft : kSlide);
                return;
            }
            break;
        case Qt::Key_Escape:
            if (m_tabStep >= 0 && m_drag == Drag::None)
            {
                setTabMarker(-1, -1);  // first the tab marker, the next time the marks
                return;
            }
            if (!m_markers.empty() && m_drag == Drag::None)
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
                (void)shift(direction, 0);
            else
                break;
            return;
        }
        case Qt::Key_Up:
        case Qt::Key_Down:
        {
            // a semitone, with Shift an octave
            if (m_markers.empty() || (keys != Qt::NoModifier && keys != Qt::ShiftModifier)) break;
            const int semitones = (keys == Qt::ShiftModifier ? 12 : 1) * (event->key() == Qt::Key_Up ? 1 : -1);
            (void)shift(0, semitones);
            return;
        }
        default:
            break;
    }
    QWidget::keyPressEvent(event);
}

void NoteGrid::contextMenuEvent(QContextMenuEvent* event)
{
    // the right click has just deleted a note: no menu on top of that
    if (m_rightClickDeleted)
    {
        m_rightClickDeleted = false;
        return;
    }
    if (laneMenu(*event)) return;  // Stage 28d: Delete point, Clear lane
    const QPoint place = event->pos();
    // 34m-10f-6b: in the Breath marks lane the right click deletes the mark under it; otherwise nothing
    if (m_breathes && place.y() >= breathTop() && place.y() < gridTop())
    {
        if (const int character = breathMarkAt(place); character >= 0) (void)deleteBreathMark(character);
        return;
    }
    // Stage 26d (S-T5 a C): in the tab lines as well — a number is marked for this like a note
    const bool inTab = tabStringAt(place.y()) >= 0;
    if (inTab)
    {
        if (const int slot = tabNoteAt(place); slot >= 0 && !isMarked(m_pattern.notes[static_cast<std::size_t>(slot)]))
        {
            const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
            mark({{note.step, note.height}});
        }
    }
    if (place.x() < kKeyboardWidth || (!inTab && place.y() < gridTop()) || place.y() >= loudnessTop()) return;
    const int here = std::clamp(stepUnder(place.x()), 0, std::max(0, steps() - 1));
    const bool anything = !m_markers.empty();
    QMenu menu(this);
    menu.addAction(tr("Copy"), QKeySequence(Qt::CTRL | Qt::Key_C), this, [this] { (void)copy(); })->setEnabled(anything);
    menu.addAction(tr("Cut"), QKeySequence(Qt::CTRL | Qt::Key_X), this, [this] { (void)cutOut(); })
        ->setEnabled(anything);
    menu.addAction(tr("Paste here"), this, [this, here] { (void)insertAt(here); })->setEnabled(hasCopy());
    menu.addAction(tr("Duplicate"), QKeySequence(Qt::CTRL | Qt::Key_D), this, [this] { (void)duplicate(); })
        ->setEnabled(anything);
    menu.addAction(tr("Delete"), QKeySequence(Qt::Key_Delete), this, [this] { (void)deleteSelection(); })
        ->setEnabled(anything);
    addVoiceMenu(menu);  // 31g
    addManualMenu(menu);   // S304
    // F (stage 23f, S-U2 a): the string of the marked notes — Auto or a particular one
    if (m_strings.isStringInstrument())
    {
        QMenu* stringIndex = menu.addMenu(tr("String"));
        stringIndex->setObjectName(QStringLiteral("instrumentStringMenu"));
        stringIndex->setEnabled(anything);
        const std::vector<Handle> all = grips();
        std::vector<std::size_t> marked;
        for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
            if (isMarked(m_pattern.notes[i])) marked.push_back(i);
        // the common setting of the marked ones; -2 = different
        int shared = marked.empty() ? -2 : m_pattern.notes[marked.front()].stringIndex;
        for (const std::size_t i : marked)
            if (m_pattern.notes[i].stringIndex != shared) shared = -2;
        QString autoText = tr("Auto");
        if (marked.size() == 1) autoText = tr("Auto (now %1)").arg(stringNumber(m_strings, all[marked.front()].stringIndex));
        QAction* automatic = stringIndex->addAction(autoText, this, [this] { (void)setString(-1); });
        automatic->setCheckable(true);
        automatic->setChecked(shared == -1);
        for (int numberText = 1; numberText <= m_strings.count(); ++numberText)
        {
            const int position = m_strings.count() - numberText;
            bool possible = true;
            for (const std::size_t i : marked) possible = possible && grabbableOn(m_strings, position, m_pattern.notes[i].height);
            QString text = QStringLiteral("%1 · %2").arg(numberText).arg(toneName(m_strings.openNote[static_cast<std::size_t>(position)] + m_strings.capo));
            if (!possible) text += tr(" (not playable)");
            QAction* entry = stringIndex->addAction(text, this, [this, position] { (void)setString(position); });
            entry->setCheckable(true);
            entry->setChecked(shared == position);
            entry->setEnabled(possible);
        }

        // L (stage 24e, S-W5 a): Strum for the steps of the marked notes
        QMenu* strum = menu.addMenu(tr("Strum"));
        strum->setObjectName(QStringLiteral("instrumentStrumMenu"));
        strum->setEnabled(anything);
        const std::vector<int> strumSteps = markedSteps();
        // the common kind and the common Spread; empty = different
        std::optional<StrokeKind> kind;
        std::optional<double> spread;
        for (std::size_t k = 0; k < strumSteps.size(); ++k)
        {
            const Stroke* e = strokeAt(m_pattern, strumSteps[k]);
            const StrokeKind a = e != nullptr ? e->kind : StrokeKind::Hand;
            const double s = e != nullptr ? e->spreadMs : -1.0;
            if (k == 0)
            {
                kind = a;
                spread = s;
            }
            if (kind && *kind != a) kind.reset();
            if (spread && *spread != s) spread.reset();
        }
        const std::pair<StrokeKind, QString> kinds[] = {{StrokeKind::Hand, tr("Follow hand")},
                                                         {StrokeKind::Down, tr("Down")},
                                                         {StrokeKind::Up, tr("Up")},
                                                         {StrokeKind::Together, tr("Together")}};
        for (const auto& [valueBox, name] : kinds)
        {
            QAction* a = strum->addAction(name, this, [this, valueBox] { (void)setStrokeKind(valueBox); });
            a->setCheckable(true);
            a->setChecked(kind && *kind == valueBox);
        }
        strum->addSeparator();
        const QString spreadText = spread && *spread >= 0.0 ? tr("Spread... (%1 ms)").arg(*spread)
                                   : spread ? tr("Spread... (like the pattern, %1 ms)").arg(m_pattern.strum.spreadMs)
                                            : tr("Spread...");
        strum->addAction(spreadText, this, [this, spread] { askSpread(spread.value_or(-1.0)); });

        // L: the articulations of the marked notes as check marks
        menu.addSeparator();
        std::vector<std::size_t> allMarked;
        for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
            if (isMarked(m_pattern.notes[i])) allMarked.push_back(i);
        // E (stage 26d, S-L3 a): below them Legato and Slide
        for (const int bit : {kPalmMute, kLetRing, kTapping, kHarmonic, kLegato, kSlide})
        {
            bool allCarry = !allMarked.empty();
            for (const std::size_t i : allMarked)
                allCarry = allCarry && (m_pattern.notes[i].articulations & bit) != 0;
            QAction* checkBox = menu.addAction(articulationName(bit), this, [this, bit] { (void)toggleArticulation(bit); });
            checkBox->setCheckable(true);
            checkBox->setChecked(allCarry);
            checkBox->setEnabled(anything);
        }

        // F (stage 26d, S-L3 a): Bend — the templates, the amount, Edit bend...
        QMenu* bend = menu.addMenu(tr("Bend"));
        bend->setObjectName(QStringLiteral("instrumentBendMenu"));
        bend->setEnabled(anything);
        // what all marked ones have in common; otherwise no check mark
        std::optional<std::optional<BendTemplate>> shape;
        std::optional<double> height;
        for (std::size_t k = 0; k < allMarked.size(); ++k)
        {
            const std::vector<BendPoint>& b = m_pattern.notes[allMarked[k]].bend;
            if (k == 0)
            {
                shape = bendTemplateOf(b);
                height = bendHeight(b);
            }
            if (shape && *shape != bendTemplateOf(b)) shape.reset();
            if (height && *height != bendHeight(b)) height.reset();
        }
        for (const BendTemplate templateValue : {BendTemplate::None, BendTemplate::Bend, BendTemplate::BendRelease, BendTemplate::PreBend,
                                          BendTemplate::PreBendRelease})
        {
            QAction* a = bend->addAction(bendTemplateName(templateValue), this, [this, templateValue] { (void)setBendTemplate(templateValue); });
            a->setCheckable(true);
            a->setChecked(shape && *shape == templateValue);
        }
        bend->addSeparator();
        for (const double h : bendHeights())
        {
            QAction* a = bend->addAction(tr("Height %1").arg(bendText(h)), this, [this, h] { (void)setBendHeight(h); });
            a->setCheckable(true);
            a->setChecked(height && *height == h);
        }
        bend->addSeparator();
        bend->addAction(tr("Edit bend..."), this, [this] { askBend(); });
    }
    addBowMenu(menu);  // 36-8f
    // 34m-10h-4 (sketch approved, Patrik S296, XB2 a): how the marked notes are slurred to the previous one — exactly one
    if (m_slurs)
    {
        menu.addSeparator();
        menu.addAction(tr("Bind to the previous note"))->setEnabled(false);  // the heading of the choice
        auto* group = new QActionGroup(&menu);
        const std::tuple<int, QString, QKeySequence> kinds[] = {{0, tr("Tongued (not bound)"), QKeySequence()},
                                                                {kLegato, tr("Legato"), QKeySequence(Qt::Key_L)},
                                                                {kSoft, articulationName(kSoft), QKeySequence(Qt::Key_T)},
                                                                {kSlide, articulationName(kSlide), QKeySequence(Qt::Key_S)}};
        for (const auto& [bit, name, key] : kinds)
        {
            bool all = anything;
            for (const Note& n : m_pattern.notes)
                if (isMarked(n)) all = all && (n.articulations & kSlurred) == bit;
            QAction* choice = menu.addAction(name, key, this, [this, b = bit] { (void)setSlurKind(b); });
            choice->setObjectName(QStringLiteral("instrumentBind%1").arg(bit));
            choice->setCheckable(true);
            choice->setActionGroup(group);
            choice->setChecked(all);
            choice->setEnabled(anything);
        }
    }
    addReedMenu(menu);  // 37-8e
    // 34m-8 (sketch approved, Patrik S271): Fall, Doit, Growl on an instrument whose core reads them
    if ((m_blownWays & kBlown) != 0)
    {
        menu.addSeparator();
        for (const int bit : {kFall, kDoit, kGrowl})
        {
            if ((m_blownWays & bit) == 0) continue;  // 38-8
            bool allCarry = anything;
            for (const Note& n : m_pattern.notes)
                if (isMarked(n)) allCarry = allCarry && (n.articulations & bit) != 0;
            QAction* checkBox = menu.addAction(articulationName(bit), this, [this, bit] { (void)toggleArticulation(bit); });
            checkBox->setObjectName(QStringLiteral("instrumentBlownArticulation%1").arg(bit));
            checkBox->setCheckable(true);
            checkBox->setChecked(allCarry);
            checkBox->setEnabled(anything);
        }
    }
    menu.addSeparator();
    menu.addAction(tr("Select all"), QKeySequence(Qt::CTRL | Qt::Key_A), this, [this] { markAll(); });
    lumi::ui::showMenu(menu, event->globalPos());
}

void NoteGrid::zoomTime(double factor, int fixedX)
{
    const double old = m_stepWidth;
    const double fresh = std::clamp(old * factor, kStepWidthMin, kStepWidthMax);
    if (fresh == old) return;
    // the step under fixedX stays at its position in the window
    const int front = std::max(0, fixedX - kKeyboardWidth);
    const double step = (front + m_rollX) / static_cast<double>(stepWidth());
    m_stepWidth = fresh;
    setScroll(static_cast<int>(std::lround(step * stepWidth())) - front, m_rollY);
    update();
    Q_EMIT scrolled();
}

void NoteGrid::setRowPercent(int percent, int fixedY)
{
    const int fresh = std::clamp(percent, lumi::ui::Axis::kHeightMin, lumi::ui::Axis::kHeightMax);
    if (fresh == m_rowPercent) return;
    // the pitch under fixedY stays at its position
    const int top = fixedY < 0 ? 0 : std::max(0, fixedY - gridTop());
    const double row = (top + m_rollY) / static_cast<double>(rowHeight());
    m_rowPercent = fresh;
    setScroll(m_rollX, static_cast<int>(std::lround(row * rowHeight())) - top);
    update();
    Q_EMIT scrolled();
}

void NoteGrid::fitTo()
{
    // the width: the whole pattern — rounded down, because drawing uses whole pixels
    // (`stepWidth()` rounds; a fraction of 0.5 or more would let the pattern extend beyond the edge)
    const int number = std::max(1, steps());
    m_stepWidth = std::clamp(std::floor(static_cast<double>(viewWidth()) / number), kStepWidthMin, kStepWidthMax);
    // the height: the notes with one row of clearance above and below (without notes: normal height around C4)
    int low = 60;
    int high = 60;
    if (!m_pattern.notes.empty())
    {
        const auto [min, max] = std::minmax_element(m_pattern.notes.begin(), m_pattern.notes.end(),
                                                    [](const Note& a, const Note& b) { return a.height < b.height; });
        low = min->height;
        high = max->height;
        const int rows = high - low + 3;
        const int percent = viewHeight() * 100 / (rows * kRowHeight);
        m_rowPercent = std::clamp(percent - percent % lumi::ui::Axis::kHeightStep, lumi::ui::Axis::kHeightMin,
                                     lumi::ui::Axis::kHeightMax);
    }
    else
        m_rowPercent = 100;
    setScroll(0, m_rollY);
    showPitch((low + high) / 2);
    update();
    Q_EMIT scrolled();  // the scroll bars of the window follow
}

void NoteGrid::wheelEvent(QWheelEvent* event)
{
    const Qt::KeyboardModifiers keys =
        event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    // with a modifier key the system may report the wheel as horizontal: what counts is the axis that moves
    const int notches = event->angleDelta().y() != 0 ? event->angleDelta().y() : event->angleDelta().x();
    if (notches == 0) return;
    // E-Z1 a: Ctrl+wheel the time, Alt+wheel the height, Ctrl+Alt+wheel both — like the timeline
    const bool time = keys == Qt::ControlModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    const bool height = keys == Qt::AltModifier || keys == (Qt::ControlModifier | Qt::AltModifier);
    if (time || height)
    {
        if (time)
            zoomTime(std::pow(lumi::ui::Axis::kZoomStep, notches / 120.0),
                      static_cast<int>(event->position().x()));
        if (height)
        {
            // the height goes in whole steps: a fine wheel accumulates until it makes one detent
            m_wheelRest += notches;
            const int whole = m_wheelRest / 120;
            m_wheelRest -= whole * 120;
            if (whole != 0)
                setRowPercent(m_rowPercent + whole * lumi::ui::Axis::kHeightStep,
                                 static_cast<int>(event->position().y()));
            lumi::ui::Axis::detachAltFromMenu(*event);
        }
        event->accept();
        return;
    }
    // the wheel scrolls the pitches, with Shift the time
    if (event->modifiers() & Qt::ShiftModifier)
        setScroll(m_rollX - notches * stepWidth() * 4 / 120, m_rollY);
    else
        setScroll(m_rollX, m_rollY - notches * rowHeight() * 3 / 120);
    Q_EMIT scrolled();
    event->accept();
}

void NoteGrid::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    setScroll(m_rollX, m_rollY);
    Q_EMIT scrolled();
}

// =============================================================================
// InstrumentEditor
// =============================================================================

InstrumentEditor::InstrumentEditor(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopInstrumentEditor"));
    setupUI();
}

void InstrumentEditor::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    auto* header = new QHBoxLayout;
    m_basisName = new QLabel(this);
    m_basisName->setObjectName(QStringLiteral("instrumentBase"));
    m_users = new QLabel(this);
    m_users->setObjectName(QStringLiteral("instrumentUsers"));
    m_users->setEnabled(false);  // gray: information
    m_bars = new QSpinBox(this);
    m_bars->setObjectName(QStringLiteral("instrumentBars"));
    m_bars->setRange(kBarsMin, kBarsMax);
    m_bars->setKeyboardTracking(false);
    m_bars->setToolTip(tr("Length of the pattern in bars; its clips grow and shrink with it"));
    // B2 a (S124): when made longer, the new bars repeat the previous ones
    m_repeat = new QCheckBox(tr("Repeat when lengthening"), this);
    m_repeat->setObjectName(QStringLiteral("instrumentRepeatBars"));
    m_repeat->setToolTip(tr("On: more bars repeat the bars you have — one bar becomes four of the same. Off: "
                                 "the new bars are empty"));
    m_repeat->setChecked(repeatWhenLengthening());
    connect(m_repeat, &QCheckBox::toggled, this, [](bool on) { setRepeatWhenLengthening(on); });
    m_play = new QPushButton(tr("Play pattern"), this);
    m_play->setObjectName(QStringLiteral("instrumentPlay"));
    m_play->setToolTip(tr("Play only this pattern, in a loop"));
    m_peak = new QLabel(QStringLiteral("–"), this);
    m_peak->setObjectName(QStringLiteral("instrumentPeak"));
    m_peak->setMinimumWidth(36);
    m_peak->setToolTip(tr("Peak of the mixed loop while it plays; above 1 it clips"));
    header->addWidget(new QLabel(tr("Base"), this));
    header->addWidget(m_basisName);
    header->addWidget(m_users);
    header->addStretch(1);
    // E-Z1 a (S135): Fit — the whole pattern in width, the notes in height; the
    // tooltip names the gestures as in the timeline (without the middle mouse button)
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("instrumentFit"));
    fit->setToolTip(tr("The whole pattern in width, the notes in height") + QStringLiteral("\n") +
                    lumi::ui::Axis::zoomGestures().mid(0, 5).join(QLatin1Char('\n')));
    connect(fit, &QPushButton::clicked, this, [this] { m_grid->fitTo(); });
    header->addWidget(fit);
    header->addSpacing(8);
    header->addWidget(new QLabel(tr("Bars"), this));
    header->addWidget(m_bars);
    header->addWidget(m_repeat);
    header->addWidget(m_play);
    // E1 a (S124): the effects of the reference clip on or off — the same switch as in the loop
    m_fx = new QPushButton(QStringLiteral("FX"), this);
    m_fx->setObjectName(QStringLiteral("instrumentFx"));
    m_fx->setCheckable(true);
    m_fx->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("FX")) + 28);
    connect(m_fx, &QPushButton::clicked, this, [this](bool on) { (void)setEffectsOn(on); });
    header->addWidget(m_fx);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    outer->addLayout(header);

    auto* row = new QHBoxLayout;
    // the name of the instrument as text; it is selected in the "Instruments" window
    // (stage 14c, decision P1 a — until S113 there was a drop-down list here)
    m_instrument = new QLabel(this);
    m_instrument->setObjectName(QStringLiteral("instrumentSound"));
    m_instrument->setMinimumWidth(130);
    {
        QFont bold = m_instrument->font();
        bold.setBold(true);
        m_instrument->setFont(bold);
    }
    m_instrumentBrowse = new QPushButton(tr("Browse..."), this);
    m_instrumentBrowse->setObjectName(QStringLiteral("instrumentBrowse"));
    m_instrumentBrowse->setToolTip(
        tr("Open the Instruments window: search, filter by genre, listen, and use an instrument in this pattern"));
    m_loudness = new QSlider(Qt::Horizontal, this);
    m_loudness->setObjectName(QStringLiteral("instrumentVolume"));
    m_loudness->setRange(0, 100);
    m_loudness->setFixedWidth(110);
    m_loudness->setToolTip(tr("Volume of the pattern"));
    m_pan = new QSlider(Qt::Horizontal, this);
    m_pan->setObjectName(QStringLiteral("instrumentPan"));
    m_pan->setRange(-100, 100);
    m_pan->setFixedWidth(110);
    m_pan->setToolTip(tr("Pan: left to right"));
    m_muted = new QToolButton(this);
    m_muted->setObjectName(QStringLiteral("instrumentMute"));
    m_muted->setText(QStringLiteral("M"));
    m_muted->setCheckable(true);
    m_muted->setToolTip(tr("Mute this pattern"));
    m_instrumentEdit = new QPushButton(tr("Edit instrument..."), this);
    m_instrumentEdit->setObjectName(QStringLiteral("instrumentEdit"));
    m_instrumentEdit->setToolTip(
        tr("Open the instrument creator; a built-in instrument becomes the template of your own file"));
    m_instrumentLoad = new QPushButton(tr("Load instrument..."), this);
    m_instrumentLoad->setObjectName(QStringLiteral("instrumentLoad"));
    m_instrumentLoad->setToolTip(tr("Use an instrument file (.lvinst) for this pattern"));
    m_chords = new QPushButton(tr("Chords..."), this);
    m_chords->setObjectName(QStringLiteral("instrumentChords"));
    m_chords->setToolTip(tr("Open the Chords window: chord shapes for this tuning — listen, and insert one\n"
                             "at the insert marker or drag it onto the tab lines or the piano roll"));
    row->addWidget(new QLabel(tr("Instrument"), this));
    // the file icon of the instruments before the name (S120, decision Patrik A2 a)
    if (const QIcon marker = lumi::ui::fileKindIcon(QStringLiteral("lvinst")); !marker.isNull())
    {
        auto* icon = new QLabel(this);
        icon->setObjectName(QStringLiteral("instrumentSoundIcon"));
        icon->setPixmap(marker.pixmap(18, 18));
        row->addWidget(icon);
    }
    row->addWidget(m_instrument);
    row->addWidget(m_instrumentBrowse);
    row->addWidget(m_instrumentEdit);
    row->addWidget(m_instrumentLoad);
    row->addWidget(m_chords);
    // A (stage 23f, S-U2 a): String choice — only if the instrument carries strings
    m_stringChoiceName = new QLabel(tr("String choice"), this);
    m_stringChoice = new QComboBox(this);
    m_stringChoice->setObjectName(QStringLiteral("instrumentStringChoice"));
    m_stringChoice->addItem(tr("Per chord"), static_cast<int>(StringChoice::PerSound));
    m_stringChoice->addItem(tr("Follow hand"), static_cast<int>(StringChoice::Hand));
    m_stringChoice->setToolTip(tr("How a note without its own string finds one, in this pattern.\n"
                                "Per chord: notes sounding together on different strings, frets close together.\n"
                                "Follow hand: the same, but staying near where the hand was."));
    row->addSpacing(8);
    row->addWidget(m_stringChoiceName);
    row->addWidget(m_stringChoice);
    connect(m_stringChoice, &QComboBox::activated, this,
            [this](int index) { setStringChoice(static_cast<StringChoice>(m_stringChoice->itemData(index).toInt())); });
    row->addWidget(new QLabel(tr("Volume"), this));
    row->addWidget(m_loudness);
    row->addWidget(new QLabel(tr("Pan"), this));
    row->addWidget(m_pan);
    row->addWidget(m_muted);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("instrumentHint"));
    m_hint->setEnabled(false);  // gray: information
    row->addSpacing(12);
    row->addWidget(m_hint);
    row->addStretch(1);
    // SPT-2 (§4q): the gesture under the mouse in the lanes, on the right in the same row
    m_gestureHint = new QLabel(this);
    m_gestureHint->setObjectName(QStringLiteral("instrumentGestureHint"));
    m_gestureHint->setEnabled(false);
    row->addWidget(m_gestureHint);
    outer->addLayout(row);
    // Stage 15a (RS1 a, SK15a-1 a): the loop's grid, display only, plus the Swing offset
    // of this pattern (RS1-1 a) — the same row as in the drum editor
    m_gridRow = new GridRow(QStringLiteral("instrument"), this);
    connect(m_gridRow, &GridRow::offsetChanged, this, &InstrumentEditor::setSwingOffset);
    outer->addWidget(m_gridRow);
    // H (stage 24e, S-W5 a): Strum of this pattern — the same element as N in the creator,
    // in the loop's grid; only if the instrument carries strings
    m_strumRow = new StrumRow(QStringLiteral("editorStrum"), this);
    m_strumRow->setHint(tr("for every chord of this pattern"));
    connect(m_strumRow, &StrumRow::changed, this, [this](const Strum& strum) { setStrum(strum); });
    outer->addWidget(m_strumRow);
    {
        // Stage 28d (sketch §1a, SK1 a): the Lanes row — per lane the instrument carries,
        // a check box with the full name (the check boxes are set by `showLaneRow`); at the end the Tab
        // check box (F, stage 26c, S-T5 a; until stage 28c at the end of the Strum row)
        m_laneRow = new QWidget(this);
        m_laneRow->setObjectName(QStringLiteral("editorLanes"));
        auto* series = new QHBoxLayout(m_laneRow);
        series->setContentsMargins(0, 0, 0, 0);
        m_laneTitle = new QLabel(tr("Lanes"), m_laneRow);
        m_laneTitle->setToolTip(tr("Show or hide the lanes above the notes. Hiding only hides — the values stay and play;\n"
                                   "a dot after the name: hidden, still playing. Right-click in a lane: Clear lane"));
        series->addWidget(m_laneTitle);
        // 36-8f (sketch S321): the Bow lane first, only on a bowed instrument
        m_bowCheckBox = new QCheckBox(tr("Bow"), m_laneRow);
        m_bowCheckBox->setObjectName(QStringLiteral("editorBow"));
        m_bowCheckBox->setToolTip(tr("Show the strokes of the bow above the notes. Click a stroke: Alternate, Down, Up in turn"));
        m_bowCheckBox->setChecked(true);
        m_bowCheckBox->setVisible(false);
        series->addWidget(m_bowCheckBox);
        series->addStretch(1);
        m_tabCheckBox = new QCheckBox(tr("Tab"), m_laneRow);
        m_tabCheckBox->setObjectName(QStringLiteral("editorTab"));
        m_tabCheckBox->setToolTip(tr("Show the tab lines above the notes: one line per string,\n"
                                  "the fret at every note. Click a line and type a fret; drag a number to another line"));
        m_tabCheckBox->setChecked(!geometryRemembered() || QSettings().value(QLatin1String(kShownTab), true).toBool());
        series->addWidget(m_tabCheckBox);
        // 31g (sketch approved, Patrik S304): the Voices check box, below it its row
        m_voicesCheckBox = new QCheckBox(tr("Voices"), m_laneRow);
        m_voicesCheckBox->setObjectName(QStringLiteral("editorVoicesOn"));
        m_voicesCheckBox->setToolTip(tr("Colour the notes by voice — the hands at the piano, the parts of a score. "
                                      "Only for the eye and for editing, the sound stays the same"));
        series->addWidget(m_voicesCheckBox);
        outer->addWidget(m_laneRow);
        m_voiceRow = new VoiceRow(this);
        m_voiceRow->setVisible(false);
        outer->addWidget(m_voiceRow);
    }
    {
        // 34m-10f-6a (sketch AZ1-S a): the Breath row below Lanes — only for an instrument that breathes
        m_breathRow = new QWidget(this);
        m_breathRow->setObjectName(QStringLiteral("editorBreath"));
        auto* series = new QHBoxLayout(m_breathRow);
        series->setContentsMargins(0, 0, 0, 0);
        auto* title = new QLabel(tr("Breath"), m_breathRow);
        title->setToolTip(tr("How the player breathes in this pattern"));
        series->addWidget(title);
        m_lungsCheckBox = new QCheckBox(tr("Lungs"), m_breathRow);
        m_lungsCheckBox->setObjectName(QStringLiteral("editorLungs"));
        m_lungsCheckBox->setToolTip(tr("On: the player has only the air in the lungs — a note ends when they are empty.\n"
                                    "They fill at a breath mark and at a rest long enough to breathe.\n"
                                    "Off: every note sounds as long as it is written"));
        series->addWidget(m_lungsCheckBox);
        m_airSupply = new QDoubleSpinBox(m_breathRow);
        m_airSupply->setObjectName(QStringLiteral("editorLungCapacity"));
        m_airSupply->setRange(kLungsMinL, kLungsMaxL);
        m_airSupply->setDecimals(1);
        m_airSupply->setSingleStep(0.1);
        m_airSupply->setSuffix(QStringLiteral(" l"));
        m_airSupply->setKeyboardTracking(false);
        m_airSupply->setToolTip(tr("Air the player can use per breath, in litres (default 4.0 l; trumpeters measured 5.3 to 5.7 l "
                                "vital capacity)"));
        series->addWidget(m_airSupply);
        m_spreadCheckBox = new QCheckBox(tr("Spread"), m_breathRow);
        m_spreadCheckBox->setObjectName(QStringLiteral("editorSpread"));
        m_spreadCheckBox->setToolTip(tr("On: every occurrence of a note gets its own small, fixed intonation offset on the lip,\n"
                                    "as players measured by Bertsch (1998) — heard when it plays, not drawn as a lane.\n"
                                    "Two channels with the same pattern then differ"));
        series->addWidget(m_spreadCheckBox);
        m_breathButton = new QPushButton(tr("Breathe from notes..."), m_breathRow);
        m_breathButton->setObjectName(QStringLiteral("editorBreatheFromNotes"));
        m_breathButton->setToolTip(tr("Set breath marks from the notes: at every rest long enough to breathe, then inside phrases\n"
                                   "where the lungs would run empty — after the longest note once half the air is used.\n"
                                   "Marks already there stay; one step to undo"));
        series->addWidget(m_breathButton);
        m_breathSum = new QLabel(m_breathRow);
        m_breathSum->setObjectName(QStringLiteral("editorBreathSum"));
        m_breathSum->setEnabled(false);  // gray: information
        series->addSpacing(8);
        series->addWidget(m_breathSum);
        m_breathMessage = new QLabel(m_breathRow);
        m_breathMessage->setObjectName(QStringLiteral("editorBreathMessage"));
        m_breathMessage->setEnabled(false);
        series->addSpacing(8);
        series->addWidget(m_breathMessage);
        series->addStretch(1);
        outer->addWidget(m_breathRow);
        m_breathRow->setVisible(false);
        connect(m_lungsCheckBox, &QCheckBox::toggled, this, [this](bool on) { setLungs(on); });
        connect(m_spreadCheckBox, &QCheckBox::toggled, this, [this](bool on) { setSpread(on); });
        connect(m_airSupply, &QDoubleSpinBox::valueChanged, this, [this](double liters) { setAirSupply(liters); });
        connect(m_breathButton, &QPushButton::clicked, this, [this] { (void)breatheFromNotes(); });
        m_breathDoneTimer = new QTimer(this);
        m_breathDoneTimer->setInterval(50);
        connect(m_breathDoneTimer, &QTimer::timeout, this, &InstrumentEditor::checkBreath);
    }

    // --- the grid with its scroll bars
    auto* body = new QGridLayout;
    body->setSpacing(0);
    m_grid = new NoteGrid(this);
    m_grid->setTabOn(m_tabCheckBox->isChecked());
    connect(m_bowCheckBox, &QCheckBox::toggled, this, [this](bool on) {
        m_grid->setBowVisible(on);
        fitScrollBars();
    });
    connect(m_tabCheckBox, &QCheckBox::toggled, this, [this](bool on) {
        m_grid->setTabOn(on);
        fitScrollBars();  // the notes have more or less height
        if (geometryRemembered()) QSettings().setValue(QLatin1String(kShownTab), on);
    });
    m_rollY = new QScrollBar(Qt::Vertical, this);
    m_rollX = new QScrollBar(Qt::Horizontal, this);
    body->addWidget(m_grid, 0, 0);
    body->addWidget(m_rollY, 0, 1);
    body->addWidget(m_rollX, 1, 0);
    body->setRowStretch(0, 1);
    body->setColumnStretch(0, 1);
    outer->addLayout(body, 1);
    // G (stage 23f, S-U2 a): what the signs at the notes mean — only with strings
    // M (stage 24e, S-W5 a): plus the arrows of the Strum lane and the abbreviations of the articulations
    // G (stage 26c, S-T5 a): plus the tab lines
    m_stringHint = new QLabel(tr("number = string (1 = highest) · pin = set by you · ! = not playable, sounds on the "
                                    "nearest string · Strum lane (top): ↓ ↑ grey = from the hand, blue = set by you, ≡ = "
                                    "together, T = tapped, click to change · Tab lines: click a line and type a fret (two "
                                    "digits quickly for 10 and up), drag a number to another line = the same note on that "
                                    "string · PM palm mute · LR let ring · T tapping · ◇ "
                                    "harmonic · H/P (h, p) hammer-on / pull-off, SL (/) slide, ↗ bend with its height "
                                    "(½, full, 1½) · right-click a note: String, Strum, playing styles, Bend"),
                                 this);
    m_stringHint->setObjectName(QStringLiteral("instrumentStringHint"));
    m_stringHint->setEnabled(false);
    m_stringHint->setWordWrap(true);
    outer->addWidget(m_stringHint);
    // 34m-10h-4 (XB2 a, E): the same for blown notes
    m_slurHint = new QLabel(this);  // its text comes with the instrument (`NoteGrid::hintOfBlown`)
    m_slurHint->setObjectName(QStringLiteral("instrumentBindHint"));
    m_slurHint->setEnabled(false);
    m_slurHint->setWordWrap(true);
    m_slurHint->setVisible(false);
    outer->addWidget(m_slurHint);
    // 36-8f (sketch S321): the same for bowed notes
    m_bowHint = new QLabel(tr("⊓ down · V up · dot = set by you · upright line = the bow turns within the note · arc = legato, one "
                              "stroke · SL slide · Sp spiccato · Tr tremolo · CL col legno · Pz pizzicato · number = string (1 = "
                              "highest), pin = set by you · red ! = does not work that way, hover says why · right-click a note, or "
                              "select notes and press L / S / P"),
                           this);
    m_bowHint->setObjectName(QStringLiteral("instrumentBowHint"));
    m_bowHint->setEnabled(false);
    m_bowHint->setWordWrap(true);
    m_bowHint->setVisible(false);
    outer->addWidget(m_bowHint);
    m_voiceHint = new QLabel(this);  // 31g
    m_voiceHint->setObjectName(QStringLiteral("instrumentVoiceHint"));
    m_voiceHint->setEnabled(false);
    m_voiceHint->setWordWrap(true);
    m_voiceHint->setVisible(false);
    outer->addWidget(m_voiceHint);
    m_manualHint = new QLabel(this);  // S304
    m_manualHint->setObjectName(QStringLiteral("instrumentManualHint"));
    m_manualHint->setEnabled(false);
    m_manualHint->setWordWrap(true);
    m_manualHint->setVisible(false);
    outer->addWidget(m_manualHint);
    // how to mark several notes — or what is marked and what the keys do
    m_selectionLine = new QLabel(this);
    m_selectionLine->setObjectName(QStringLiteral("instrumentSelection"));
    m_selectionLine->setEnabled(false);
    m_selectionLine->setWordWrap(true);
    // "Right-click deletes" (request by Patrik, S113): on = the right click deletes
    // the note at once; off = it opens the menu. The app remembers the state.
    m_rightClickDeletes = new QCheckBox(tr("Right-click deletes"), this);
    m_rightClickDeletes->setObjectName(QStringLiteral("instrumentRightClickDeletes"));
    m_rightClickDeletes->setToolTip(tr("On: a right-click deletes the note under the mouse at once. Off: it opens the "
                                   "menu, which has an entry for that"));
    m_rightClickDeletes->setChecked(QSettings().value(QLatin1String(kRightClickDeletes), false).toBool());
    auto* selectionRow = new QHBoxLayout;
    selectionRow->addWidget(m_selectionLine, 1);
    selectionRow->addWidget(m_rightClickDeletes, 0, Qt::AlignTop);
    outer->addLayout(selectionRow);

    connect(m_bars, &QSpinBox::valueChanged, this, [this](int bars) { setBars(bars); });
    connect(m_play, &QPushButton::clicked, this, [this] { Q_EMIT playRequested(!m_playing); });
    connect(m_instrumentBrowse, &QPushButton::clicked, this, [this] { openPalette(); });
    connect(m_chords, &QPushButton::clicked, this, [this] { openChords(); });
    connect(m_muted, &QToolButton::toggled, this, [this](bool muted) { setMuted(muted); });
    connect(m_instrumentEdit, &QPushButton::clicked, this, [this] { (void)openCreator(); });
    connect(m_instrumentLoad, &QPushButton::clicked, this, [this] {
        QSettings settings;
        // the first time: the user's documents — a foreign file may be anywhere
        QString folder = settings.value(QLatin1String(kInstrumentFolder)).toString();
        if (folder.isEmpty() || !QFileInfo(folder).isDir())
            folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QString filePath =
            QFileDialog::getOpenFileName(this, tr("Load instrument"), folder, tr("Instrument (*.lvinst);;All files (*)"));
        if (filePath.isEmpty()) return;
        settings.setValue(QLatin1String(kInstrumentFolder), QFileInfo(filePath).absolutePath());
        // Decision E3 a (S117): copy to the own ones or leave in place. If the file already lies
        // among the own ones, there is nothing to ask.
        bool copy = QDir::cleanPath(QFileInfo(filePath).absolutePath())
                            .compare(QDir::cleanPath(ownInstrumentFolder()), Qt::CaseInsensitive) == 0;
        if (!copy)
        {
            QMessageBox prompt(this);
            prompt.setObjectName(QStringLiteral("instrumentCopyDialog"));
            prompt.setWindowTitle(tr("Instrument"));
            prompt.setIcon(QMessageBox::Question);
            prompt.setText(tr("Where should %1 be kept?").arg(QFileInfo(filePath).fileName()));
            prompt.setInformativeText(tr("A copy in My files goes along with an export and stays when the original moves. "
                                        "Without a copy the pattern names the file at\n%1")
                                         .arg(QDir::toNativeSeparators(filePath)));
            QPushButton* toOwn = prompt.addButton(tr("Copy the file to My files (recommended)"), QMessageBox::AcceptRole);
            QPushButton* inPlace = prompt.addButton(tr("Use it where it is"), QMessageBox::ActionRole);
            prompt.addButton(QMessageBox::Cancel);
            prompt.setDefaultButton(toOwn);
            prompt.exec();
            if (prompt.clickedButton() != toOwn && prompt.clickedButton() != inPlace) return;
            copy = prompt.clickedButton() == toOwn;
        }
        if (!takeInstrumentFile(filePath, copy))
            QMessageBox::warning(this, tr("Instrument"),
                                 tr("Could not copy %1 to My files").arg(QDir::toNativeSeparators(filePath)));
    });
    // a slider reports on release — not every pixel as a step for Undo
    const auto slider = [this](QSlider* control, bool pan) {
        const auto notify = [this, control, pan] {
            if (pan)
                setPan(control->value() / 100.0);
            else
                setLoudness(control->value() / 100.0);
        };
        connect(control, &QSlider::sliderReleased, this, notify);
        connect(control, &QSlider::valueChanged, this, [control, notify] {
            if (!control->isSliderDown()) notify();
        });
    };
    slider(m_loudness, false);
    slider(m_pan, true);

    connect(m_grid, &NoteGrid::changed, this, [this](const Pattern& fresh, const QString& what) {
        Loop version = m_loop;
        Pattern* target = patternIn(version, m_pattern);
        if (target == nullptr) return;
        // what the grid edits: the notes and (since stage 24a/24e) the strokes — they move along
        // when dragging and are set in the Strum lane and in the menu
        target->notes = fresh.notes;
        target->strokes = fresh.strokes;
        target->timeLanes = fresh.timeLanes;  // Stage 28d: the lanes over time
        target->voices = fresh.voices;        // 31g: the names of the voices
        version.sanitize();  // sorts the notes, shortens at the end of the pattern
        if (version == m_loop)
        {
            showAll();  // nothing changed: the grid shows again what applies
            return;
        }
        Q_EMIT edited(version, what);
    });
    connect(m_grid, &NoteGrid::toneRequested, this, &InstrumentEditor::toneRequested);
    connect(m_grid, &NoteGrid::selectionChanged, this, &InstrumentEditor::showSelection);
    // --- 31g: the voices — the grid holds what applies
    connect(m_grid, &NoteGrid::voicesChanged, this, &InstrumentEditor::showVoiceRow);
    connect(m_voicesCheckBox, &QCheckBox::toggled, m_grid, &NoteGrid::setVoicesOn);
    connect(m_voiceRow, &VoiceRow::selected, this,
            [this](int nr) { m_grid->setActiveVoice(nr == m_grid->activeVoice() ? 0 : nr); });
    connect(m_voiceRow, &VoiceRow::visibleRequested, m_grid, &NoteGrid::setVoiceVisible);
    connect(m_voiceRow, &VoiceRow::newRequested, this, [this] {
        (void)m_grid->newVoice(voiceName(m_grid->pattern(), voiceCount(m_grid->pattern()) + 1));
    });
    connect(m_voiceRow, &VoiceRow::actionRequested, this, [this](int nr, VoiceRow::Action action) {
        switch (action)
        {
            case VoiceRow::Action::Mark: m_grid->markVoice(nr); break;
            case VoiceRow::Action::OnlyThis: m_grid->showOnlyVoice(nr); break;
            case VoiceRow::Action::ShowAll: m_grid->showAllVoices(); break;
            case VoiceRow::Action::Rename: m_grid->askVoiceName(nr); break;
            case VoiceRow::Action::Remove: (void)m_grid->removeVoice(nr); break;
        }
    });
    connect(m_grid, &NoteGrid::gestureChanged, m_gestureHint, &QLabel::setText);
    const auto manualHint = [this](const QString& text) {
        m_manualHint->setText(!text.isEmpty() ? text
                                                 : tr("U = upper manual (8\u2032 front) · dashed = silent here · new notes play on the lower manual"));
    };
    manualHint({});
    connect(m_grid, &NoteGrid::manualChanged, this, manualHint);
    connect(m_grid, &NoteGrid::playheadSelected, this, &InstrumentEditor::playheadSelected);
    m_grid->setRightClickDeletes(m_rightClickDeletes->isChecked());
    connect(m_rightClickDeletes, &QCheckBox::toggled, this, [this](bool on) {
        m_grid->setRightClickDeletes(on);
        QSettings().setValue(QLatin1String(kRightClickDeletes), on);
    });
    connect(m_grid, &NoteGrid::scrolled, this, &InstrumentEditor::fitScrollBars);
    connect(m_rollX, &QScrollBar::valueChanged, this, [this](int x) { m_grid->setScroll(x, m_grid->rollY()); });
    connect(m_rollY, &QScrollBar::valueChanged, this, [this](int y) { m_grid->setScroll(m_grid->rollX(), y); });
    resize(1100, 560);
    if (geometryRemembered()) (void)restoreGeometry(QSettings().value(QLatin1String(kGeometry)).toByteArray());
}

void InstrumentEditor::rereadOwn()
{
    if (m_palette) m_palette->reread();
}

void InstrumentEditor::setGeometryRemembered(bool on)
{
    geometryRemembered() = on;
}

void InstrumentEditor::rememberGeometry() const
{
    if (geometryRemembered()) QSettings().setValue(QLatin1String(kGeometry), saveGeometry());
}

void InstrumentEditor::hideEvent(QHideEvent* event)
{
    rememberGeometry();
    QWidget::hideEvent(event);
}

void InstrumentEditor::fitScrollBars()
{
    const QSignalBlocker a(m_rollX);
    const QSignalBlocker b(m_rollY);
    m_rollX->setRange(0, m_grid->rollXMax());
    m_rollX->setPageStep(std::max(1, m_grid->viewWidth()));
    m_rollX->setSingleStep(m_grid->stepWidth());
    m_rollX->setValue(m_grid->rollX());
    m_rollY->setRange(0, m_grid->rollYMax());
    m_rollY->setPageStep(std::max(1, m_grid->viewHeight()));
    m_rollY->setSingleStep(m_grid->rowHeight());
    m_rollY->setValue(m_grid->rollY());
    // a bar that has nothing to scroll stays away
    m_rollX->setVisible(m_grid->rollXMax() > 0);
}

void InstrumentEditor::showExcerpt()
{
    // onto the notes — without notes around C4 (at the window's height roughly C3 to C5)
    int center = 60;
    if (const Pattern* target = basis(); target != nullptr && !target->notes.empty())
    {
        int low = kPitchMax;
        int high = kPitchMin;
        for (const Note& note : target->notes)
        {
            low = std::min(low, note.height);
            high = std::max(high, note.height);
        }
        center = (low + high) / 2;
    }
    m_grid->setScroll(0, m_grid->rollY());
    m_grid->showPitch(center);
    fitScrollBars();
}

void InstrumentEditor::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_shown) return;
    m_shown = true;
    showExcerpt();
}

bool InstrumentEditor::showState(const Loop& loop, const QString& pattern)
{
    const Pattern* target = loop.findPattern(pattern);
    if (target == nullptr || target->kind != PatternKind::Instrument) return false;
    const bool other = pattern != m_pattern;
    // the creator belongs to the instrument of the base being shown:
    // for another base it closes (and asks about unsaved changes)
    if (other && m_creator != nullptr && m_creator->isVisible() && !m_creator->close()) return false;
    m_loop = loop;
    m_pattern = pattern;
    showAll();
    if (other)
    {
        // SK1 a: when a pattern is opened, the lanes with values are shown
        m_grid->showLanesWithValues();
        m_grid->beginVoices();  // 31g: Voices is on if the pattern carries voices
        showLaneRow();
        fitScrollBars();
        showExcerpt();
    }
    return true;
}

void InstrumentEditor::showLaneRow()
{
    const std::vector<NoteGrid::StripLane> lanes = m_grid->offeredLanes();
    auto* series = static_cast<QHBoxLayout*>(m_laneRow->layout());
    // S304: the separator before the registers is only right again once the check boxes are
    if (m_registerSeparator == nullptr)
    {
        auto* divider = new QFrame(m_laneRow);
        divider->setFrameShape(QFrame::VLine);
        divider->setObjectName(QStringLiteral("editorStopsLine"));
        m_registerSeparator = divider;
    }
    series->removeWidget(m_registerSeparator);
    // one check box per lane offered; the number changes with the instrument and the switches
    while (m_laneCheckBoxes.size() > lanes.size())
    {
        delete m_laneCheckBoxes.back();
        m_laneCheckBoxes.pop_back();
    }
    while (m_laneCheckBoxes.size() < lanes.size())
    {
        auto* checkBox = new QCheckBox(m_laneRow);
        const auto slot = static_cast<int>(m_laneCheckBoxes.size());
        checkBox->setObjectName(QStringLiteral("editorLane%1").arg(slot));
        connect(checkBox, &QCheckBox::toggled, this, [this, slot](bool on) {
            const std::vector<NoteGrid::StripLane> now = m_grid->offeredLanes();
            if (slot >= static_cast<int>(now.size())) return;
            m_grid->setLaneVisible(now[static_cast<std::size_t>(slot)], on);
            showLaneRow();      // the dot after the name
            fitScrollBars();   // the notes have more or less height
        });
        series->insertWidget(series->indexOf(m_bowCheckBox) + 1 + slot, checkBox);
        m_laneCheckBoxes.push_back(checkBox);
    }
    for (std::size_t i = 0; i < lanes.size(); ++i)
    {
        const NoteGrid::StripLane& lane = lanes[i];
        QCheckBox* checkBox = m_laneCheckBoxes[i];
        const bool visible = m_grid->laneVisible(lane);
        const bool hidden = !visible && m_grid->hasValues(lane);
        const bool carried = !lane.line.isEmpty() ? m_grid->coreLineOf(lane.line) != nullptr
                                                    : !lane.switchControl.isEmpty() || m_grid->carries(lane.controller);
        // SK1 a: if a hidden lane carries values, there is a dot after its name
        checkBox->setText(NoteGrid::laneName(lane) + (hidden ? QString::fromUtf8(" •") : QString()));
        QString help = hidden ? tr("hidden, still playing") : QString();
        if (!carried)
            help += (help.isEmpty() ? QString() : QStringLiteral("\n")) +
                     tr("This instrument does not use it — the values stay in the pattern");
        checkBox->setToolTip(help);
        const QSignalBlocker rest(checkBox);
        checkBox->setChecked(visible);
    }
    const auto first = std::find_if(lanes.begin(), lanes.end(), [](const NoteGrid::StripLane& s) { return NoteGrid::registerSlot(s) >= 0; });
    m_registerSeparator->setVisible(first != lanes.end() && first != lanes.begin());
    series->insertWidget(series->indexOf(m_bowCheckBox) + 1 + static_cast<int>(first - lanes.begin()), m_registerSeparator);
    m_laneTitle->setVisible(!lanes.empty());  // the Voices check box is always there (31g)
}

void InstrumentEditor::showVoiceRow()
{
    const bool on = m_grid->voicesOn();
    {
        const QSignalBlocker rest(m_voicesCheckBox);
        m_voicesCheckBox->setChecked(on);
    }
    const Pattern& pattern = m_grid->pattern();
    const int active = m_grid->activeVoice();
    m_voiceRow->showState(pattern, m_grid->voicesVisible(), active);
    m_voiceRow->setVisible(on);
    m_voiceHint->setVisible(on && voiceCount(pattern) > 0);
    m_voiceHint->setText(tr("frame = new notes get this voice (now: %1) · eye = show or hide, hidden notes still play · "
                                 "right-click a voice or a note: more")
                                  .arg(voiceName(pattern, active)));
}

void InstrumentEditor::setLoop(const Loop& loop)
{
    if (m_pattern.isEmpty()) return;
    const QString sequence = followBase(m_loop, m_pattern, loop);
    m_loop = loop;
    if (sequence.isEmpty())
    {
        // the base no longer exists (its last clip was deleted, another loop loaded)
        m_pattern.clear();
        if (m_palette != nullptr) m_palette->setTarget(QString());
        close();
        return;
    }
    m_pattern = sequence;
    showAll();
}

void InstrumentEditor::showAll()
{
    const Pattern* target = basis();
    if (target == nullptr) return;
    setWindowTitle(tr("Instrument pattern: %1").arg(m_pattern));
    m_basisName->setText(m_pattern);
    m_users->setText(tr("· used by %1 clips").arg(baseUsers(m_loop, m_pattern)));
    {
        const QSignalBlocker a(m_bars);
        const QSignalBlocker c(m_loudness);
        const QSignalBlocker d(m_pan);
        const QSignalBlocker e(m_muted);
        m_bars->setValue(target->bars);
        const QSignalBlocker repeat(m_repeat);
        m_repeat->setChecked(repeatWhenLengthening());  // the other editor may have changed it
        showFx();
        // an own one and a file are shown with their title; what cannot be
        // found stays as it is — it is silent
        m_instrument->setText(instrumentDisplay(target->instrument));
        m_instrument->setToolTip(isInstrumentFile(target->instrument)
                                     ? QDir::toNativeSeparators(target->instrument)
                                     : isOwnInstrument(target->instrument)
                                           ? QDir::toNativeSeparators(ownFile(
                                                 target->instrument.mid(static_cast<int>(qstrlen(kOwnPrefix)))))
                                           : QString());
        if (!m_loudness->isSliderDown()) m_loudness->setValue(static_cast<int>(std::lround(target->loudness * 100.0)));
        if (!m_pan->isSliderDown()) m_pan->setValue(static_cast<int>(std::lround(target->pan * 100.0)));
        m_muted->setChecked(target->muted);
    }
    // Stage 23f: the strings of the instrument — without them nothing of all this is visible
    {
        Instrument instrument;
        const bool found = fetchInstrument(target->instrument, instrument);
        const StringSet strings = found ? instrument.strings : StringSet{};
        const bool withStrings = strings.isStringInstrument();
        m_grid->setStrings(strings);
        // Stage 28d (SF6 a, SF7 a): only the lanes the instrument carries; an instrument
        // that cannot be found shows all
        std::array<bool, kControlLanes> carries{true, true, true, true, true};
        if (found)
            for (const ControlLane s : kAllControlLanes) carries[static_cast<std::size_t>(s)] = carriesLane(instrument, s);
        // SV1 a: the default of the Vibrato lane is the depth of the layer — shown is that of the first one
        m_grid->setCarriedLanes(carries, found ? instrumentPitchRangeHt(instrument) : kPitchSemitonesMax,
                                       found && !instrument.layers.empty() ? instrument.layers.front().vibratoCent : 0.0);
        // GS-5-3 (GS15 a): the Pedals lane only with a pedal mechanism
        m_grid->setHarpPedals(found ? harpPedals(instrument) : std::nullopt);
        // 34m-8 (sketch S271): the switches of the core as lanes, Fall / Doit / Growl on a blown instrument
        if (found)
        {
            const InstrumentInfo a = infoOf(instrument);
            m_grid->setCoreSwitches(a.switches);
            m_grid->setSlurs(a.slurs && !a.bow, a.soundingKeys);  // 34m-10h-4
            m_grid->setBlownWays(a.blownWays, a.trills, a.unshaped);  // 37-8e, 38-8
            m_grid->setBow(a.bow);  // 36-8f
            m_grid->setCoreLines(a.lines);  // 34m-10e (sketch S280): breath and lip for brass
            showBreathRow(*target, &a);            // 34m-10f-6a
            m_grid->setBreathes(a.flow.has_value());  // 34m-10f-6b: the Breath marks lane
        }
        else
        {
            m_grid->setCoreSwitches({});
            m_grid->setSlurs(false);
            m_grid->setBlownWays(0, false);
            m_grid->setBow(std::nullopt);
            m_grid->setCoreLines({});
            showBreathRow(*target, nullptr);
            m_grid->setBreathes(false);
        }
        // 34m-9 (NT1 a, sketch S273): the keys the core does not play hatched; notes there red with "!"
        m_grid->setPlayable(found ? corePlayableKeys(instrument) : std::vector<core_models::PlayableKey>{});
        m_stringChoiceName->setVisible(withStrings);
        m_stringChoice->setVisible(withStrings);
        m_stringHint->setVisible(withStrings);
        QString laneHint;  // 38-8: what the ends of the line of the lips or the head are
        for (const char* line : {"lip", "head"})
            if (const CoreLineSpec* l = m_grid->coreLineOf(QLatin1String(line)); l != nullptr && !l->meaning.isEmpty())
                laneHint = tr("lane %1: %2").arg(trTable(l->name), trTable(l->meaning));
        m_slurHint->setText(NoteGrid::hintOfBlown(m_grid->blownWays(), laneHint));
        m_slurHint->setVisible(m_grid->isSlurring());
        m_bowHint->setVisible(m_grid->isBowed());  // 36-8f
        m_bowCheckBox->setVisible(m_grid->isBowed());
        m_manualHint->setVisible(m_grid->hasTwoManuals());  // S304
        const QSignalBlocker rest(m_stringChoice);
        m_stringChoice->setCurrentIndex(m_stringChoice->findData(static_cast<int>(target->stringChoice)));
        // H (stage 24e): the Strum row in the loop's grid
        m_strumRow->setGrid(m_loop.beatsPerBar, m_loop.stepsPerBeat);
        m_strumRow->showState(target->strum);
        m_strumRow->setVisible(withStrings);
        m_tabCheckBox->setVisible(withStrings);  // F (stage 26c)
        // D (stage 26e-2): for every instrument — with strings chord diagrams, otherwise voicings (26f, S-T14 a)
    }
    m_gridRow->showState(m_loop, *target);
    m_grid->setTempo(m_loop.bpm);
    m_grid->setPattern(*target, m_loop.beatsPerBar, m_loop.stepsPerBeat);
    showLaneRow();
    showVoiceRow();
    fitScrollBars();
    showSelection();
    // the "Instruments" window selects for this base
    if (m_palette != nullptr) m_palette->setTarget(m_pattern);
    // and the Chords window for its tuning
    if (m_chordWindow != nullptr)
    {
        Instrument instrument;
        const QString title = fetchInstrument(target->instrument, instrument) ? instrument.title : target->instrument;
        // a voicing starts in octave 3, for a bass in octave 2 (S-T14 a F)
        const int octave = InstrumentPalette::pitchForKind(instrument.kind) <= 36 ? 36 : 48;
        m_chordWindow->setTarget(m_pattern, title, m_grid->strings(), target->strum, m_loop.stepsPerBeat, octave);
    }
}

QString InstrumentEditor::instrumentDisplay(const QString& soundRef)
{
    Instrument instrument;
    const bool file = isInstrumentFile(soundRef);
    const QString brief = file ? QFileInfo(soundRef).fileName() : soundRef;
    if (!fetchInstrument(soundRef, instrument)) return tr("%1 (not found)").arg(brief);
    if (isOwnInstrument(soundRef)) return tr("%1 (My files)").arg(instrument.title);
    return file ? tr("%1 (%2)").arg(instrument.title, brief) : trTable(instrument.title);
}

void InstrumentEditor::setEngineProvider(std::function<IAudioEngine*()> provider)
{
    m_engineProvider = std::move(provider);
    if (m_creator != nullptr) m_creator->setEngineProvider(m_engineProvider);
}

InstrumentPalette* InstrumentEditor::palette() const
{
    return m_palette;
}

void InstrumentEditor::openPalette(bool showWindow)
{
    if (m_palette == nullptr)
    {
        m_palette = new InstrumentPalette(this);
        connect(m_palette, &InstrumentPalette::useRequested, this, &InstrumentEditor::setInstrument);
        // a click in the window auditions the instrument — the same way as in the creator
        connect(m_palette, &InstrumentPalette::toneRequested, this, &InstrumentEditor::instrumentToneRequested);
        // Ctrl+Z / Ctrl+Y in the window: passed on to the panel, Undo lives there
        connect(m_palette, &InstrumentPalette::undoRequested, this, &InstrumentEditor::undoRequested);
    }
    m_palette->setTarget(m_pattern);
    if (showWindow)
        m_palette->showInFront();
    else
        m_palette->reread();
    // the instrument of the base is selected — without auditioning it
    if (const Pattern* target = basis()) (void)m_palette->select(target->instrument);
}

ChordWindow* InstrumentEditor::chordWindow() const
{
    return m_chordWindow;
}

void InstrumentEditor::openChords(bool showWindow)
{
    if (m_chordWindow == nullptr)
    {
        m_chordWindow = new ChordWindow(this);
        // Use: at the insertion marker of the grid
        connect(m_chordWindow, &ChordWindow::useRequested, this, [this](const Chord& placement, int reference) {
            (void)m_grid->setChord(placement, m_grid->insertMarker(), reference);
        });
        // listen with the instrument of this pattern
        connect(m_chordWindow, &ChordWindow::previewRequested, this, [this](const Pattern& notes) {
            if (const Pattern* target = basis()) Q_EMIT chordPreviewRequested(target->instrument, notes);
        });
        connect(m_chordWindow, &ChordWindow::undoRequested, this, &InstrumentEditor::undoRequested);
    }
    showAll();  // sets the target of the window
    if (showWindow)
        m_chordWindow->showInFront();
    else
        m_chordWindow->reread();
}

void InstrumentEditor::showSelection()
{
    const auto number = m_grid->marked().size();
    QString text;
    if (number == 0)
        // otherwise nobody finds it: say how to mark
        text = tr("Shift+drag selects notes · Ctrl+click adds or removes one · a click in the bar row sets where Play "
                  "starts, Shift+click the paste marker · Ctrl+wheel zooms the time, Alt+wheel the height");
    else if (number == 1)
        text = tr("1 note selected · Ctrl+C copy · Ctrl+V paste at the marker · Ctrl+D duplicate · arrow keys move · "
                  "Shift+drag selects several");
    else
        text = tr("%1 notes selected · drag moves them together · Ctrl+C copy · Ctrl+X cut · Ctrl+V paste at the "
                  "marker · Ctrl+D duplicate · arrow keys move, Shift+Up / Down an octave · Alt+Left / Right rotate · "
                  "Del deletes")
                   .arg(number);
    if (!m_grid->message().isEmpty()) text = m_grid->message() + QStringLiteral(" · ") + text;
    m_selectionLine->setText(text);
}

void InstrumentEditor::setPlaying(bool isPlaying, double step)
{
    if (isPlaying != m_playing)
    {
        m_playing = isPlaying;
        m_play->setText(isPlaying ? tr("Stop") : tr("Play pattern"));
    }
    m_grid->setMarker(isPlaying ? step : -1.0);
    if (isPlaying) m_grid->setSecondaryMarkers({});  // own Play: only the one marker
}

void InstrumentEditor::showMarker(double step, lumi::ui::Axis::FollowPlayhead kind, std::vector<double> beside)
{
    m_grid->setMarker(step);
    m_grid->setSecondaryMarkers(std::move(beside));
    if (step < 0.0 || m_rollX->isSliderDown() || m_rollX->maximum() <= 0) return;
    const int inContent = static_cast<int>(step * m_grid->stepWidth());
    const int target = lumi::ui::Axis::scrollForMarker(kind, inContent, m_grid->viewWidth(), m_rollX->value());
    if (target != m_rollX->value()) m_rollX->setValue(target);  // the bar clamps and scrolls the grid
}

InstrumentCreator* InstrumentEditor::creator() const
{
    return m_creator;
}

bool InstrumentEditor::openCreator(bool showWindow)
{
    const Pattern* target = basis();
    Instrument instrument;
    if (target == nullptr || !fetchInstrument(target->instrument, instrument)) return false;
    if (m_creator == nullptr)
    {
        m_creator = new InstrumentCreator(this);
        // saved: the base now names this file (with Save into the same
        // file nothing changes in the loop — only the sound)
        connect(m_creator, &InstrumentCreator::saved, this, [this](const QString& filePath) {
            setInstrument(filePath);
            Q_EMIT instrumentSaved();
            // a new or changed own one: the "Instruments" window shows it at once
            if (m_palette != nullptr)
            {
                m_palette->reread();
                (void)m_palette->select(filePath);
            }
            showAll();  // the title in the row may have changed even if the reference stayed the same
        });
        connect(m_creator, &InstrumentCreator::previewRequested, this, &InstrumentEditor::instrumentPreviewRequested);
        // the recording of a sample layer (stage 11a): only whoever has the audio engine can decode
        connect(m_creator, &InstrumentCreator::sampleRequested, this, &InstrumentEditor::sampleRequested);
        m_creator->setEngineProvider(m_engineProvider);  // for "Record..." (stage 11b)
    }
    m_creator->setBeatMs(60000.0 / m_loop.bpm);  // "Repeat note" at the loop's tempo
    m_creator->openInstrument(instrument);
    if (showWindow)
    {
        m_creator->show();
        m_creator->raise();
        m_creator->activateWindow();
    }
    return true;
}

void InstrumentEditor::setHint(const QString& text)
{
    if (m_hint->text() != text) m_hint->setText(text);
}

void InstrumentEditor::setPeak(double peak)
{
    const QString text = peak < 0.0 ? QStringLiteral("–") : QString::number(peak, 'f', 2);
    if (text == m_peak->text()) return;
    m_peak->setText(text);
    // above 1 the sum overdrives (L6 a)
    m_peak->setStyleSheet(peak > 1.0 ? QStringLiteral("color: #e05050; font-weight: bold;") : QString());
}

// --- the changes: each one reports a new version of the loop ----------------

void InstrumentEditor::setBars(int bars)
{
    Loop fresh = m_loop;
    if (!setPatternBars(fresh, m_pattern, bars, repeatWhenLengthening()) || fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change pattern length"));
}

void InstrumentEditor::setInstrument(const QString& name)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr || name.isEmpty() || target->instrument == name) return;
    // S-W13 a: String choice and Strum follow the new one where the pattern carries the default of the old one
    switchDefaults(*target, stringsOf(target->instrument), stringsOf(name));
    target->instrument = name;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change instrument"));
}

bool InstrumentEditor::takeInstrumentFile(const QString& filePath, bool copy)
{
    const QString soundRef = copy ? addToOwnInstruments(filePath) : filePath;
    if (soundRef.isEmpty()) return false;
    setInstrument(soundRef);
    // a new own one: the "Instruments" window shows it at once
    if (copy && m_palette != nullptr)
    {
        m_palette->reread();
        (void)m_palette->select(soundRef);
    }
    return true;
}

void InstrumentEditor::setLoudness(double loudness)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->loudness = std::clamp(loudness, 0.0, 1.0);
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change pattern volume"));
}

void InstrumentEditor::setStringChoice(StringChoice choice)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->stringChoice = choice;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change string choice"));
}

void InstrumentEditor::setSwingOffset(double offset)
{
    Loop fresh = m_loop;
    if (!lumi::loop::setSwingOffset(fresh, m_pattern, offset)) return;
    Q_EMIT edited(fresh, tr("Change swing offset"));
}

void InstrumentEditor::setStrum(const Strum& strum)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->strum = strum;
    sanitizeStrum(target->strum, handPositions(target->strum.grid, fresh.beatsPerBar, fresh.stepsPerBeat));
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change strum"));
}

void InstrumentEditor::setPan(double pan)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->pan = std::clamp(pan, -1.0, 1.0);
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change pattern pan"));
}

void InstrumentEditor::setMuted(bool muted)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->muted = muted;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Mute pattern"));
}

void InstrumentEditor::setMarkedClip(std::optional<ClipPlace> place)
{
    m_marked = place;
    if (m_fx != nullptr) showFx();
    if (m_breathDoneTimer != nullptr && !m_pattern.isEmpty()) startSum();  // 34m-10f-6c: the Lungs lane shows the
                                                                           // reference clip
}

std::optional<ClipPlace> InstrumentEditor::referenceClip() const
{
    return lumi::loop::referenceClip(m_loop, m_pattern, m_marked);
}

bool InstrumentEditor::setEffectsOn(bool on)
{
    const std::optional<ClipPlace> place = referenceClip();
    Loop fresh = m_loop;
    if (!place || !lumi::loop::setEffectsOn(fresh, *place, on))
    {
        showFx();  // the button is back to what the clip is
        return false;
    }
    Q_EMIT edited(fresh, on ? tr("Effects on") : tr("Effects off"));
    return true;
}

void InstrumentEditor::showFx()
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

// --- 34m-10f-6a (sketch AZ1-S a): the Breath row ------------------------------------------------------------------

struct InstrumentEditor::BreathJob
{
    Loop basis;  ///< the state of the loop at the start: if it is different at the end, the result does not count
    BreathPrefill result;
    std::thread thread;
    std::atomic<bool> done{false};
    ~BreathJob()
    {
        if (thread.joinable()) thread.join();
    }
};

struct InstrumentEditor::SumJob
{
    Loop basis;     ///< the state of the loop at the start
    QString pattern;
    BreathSum result;
    std::vector<LungsState> states;  ///< 34m-10f-6c: the first pass of the reference clip, per note
    std::vector<int> ends;
    std::thread thread;
    std::atomic<bool> done{false};
    ~SumJob()
    {
        if (thread.joinable()) thread.join();
    }
};

InstrumentEditor::~InstrumentEditor() = default;

void InstrumentEditor::startSum()
{
    if (m_sumJob != nullptr)
    {
        m_sumStale = true;  // afterwards once more, with the loop as it is then
        return;
    }
    m_sumStale = false;
    const Pattern* target = basis();
    Instrument instrument;
    if (target == nullptr || !target->lungs.on || !fetchInstrument(target->instrument, instrument)) return;
    InstrumentInfo info = infoOf(instrument);
    if (!info.flow) return;
    m_sumJob = std::make_unique<SumJob>();
    SumJob* job = m_sumJob.get();
    job->basis = m_loop;
    job->pattern = m_pattern;
    // 34m-10f-6c: the Lungs lane shows the reference clip (the one marked in the loop, otherwise the first of the base)
    LoopClip clip(m_pattern, 0, 1);
    if (const std::optional<ClipPlace> place = referenceClip())
        if (const int nr = findClip(m_loop, *place); nr >= 0)
            clip = m_loop.channels[static_cast<std::size_t>(place->channel)].clips[static_cast<std::size_t>(nr)];
    job->thread = std::thread([job, loop = m_loop, pattern = *target, clip, info = std::move(info)] {
        job->result = breathSumOf(loop, pattern, info);
        std::vector<LungsState> st = lungsStatesInClip(loop, pattern, clip, info);
        std::vector<int> ends = lungsInClip(loop, pattern, clip, info);
        const std::size_t n = pattern.notes.size();
        if (st.size() >= n && ends.size() >= n)
        {
            st.resize(n);  // the first pass
            ends.resize(n);
            job->states = std::move(st);
            job->ends = std::move(ends);
        }
        job->done.store(true);
    });
    m_breathDoneTimer->start();
}

void InstrumentEditor::showBreathRow(const Pattern& pattern, const InstrumentInfo* info)
{
    const bool breathes = info != nullptr && info->flow.has_value();
    m_breathRow->setVisible(breathes);
    if (!breathes) return;
    {
        const QSignalBlocker a(m_lungsCheckBox);
        const QSignalBlocker b(m_spreadCheckBox);
        const QSignalBlocker c(m_airSupply);
        m_lungsCheckBox->setChecked(pattern.lungs.on);
        m_spreadCheckBox->setChecked(pattern.spread);
        m_airSupply->setValue(pattern.lungs.airSupplyL);
    }
    m_spreadCheckBox->setVisible(info->spread.has_value());
    m_breathButton->setEnabled(m_breathJob == nullptr);
    m_breathButton->setText(m_breathJob == nullptr ? tr("Breathe from notes...") : tr("Breathing..."));
    if (!pattern.lungs.on)
    {
        NoteGrid::LungsDisplay out;
        out.full = pattern.lungs.airSupplyL;
        m_grid->setLungsDisplay(std::move(out));  // 34m-10f-6c: the Lungs lane grayed out
        m_breathSum->setProperty("sum", false);
        m_breathSum->setText(tr("off – sounds as before"));
        m_breathSum->setToolTip(tr("Lungs off: every note sounds as long as it is written; breath marks still shorten "
                                   "the note before them"));
        m_breathSum->setStyleSheet(QString());
        return;
    }
    // the summary is computed by a thread of its own (~120 ms per change in the Kühreihen); until then the last one stays
    if (!m_breathSum->property("sum").toBool())
    {
        m_breathSum->setText(tr("Lungs %1 l · …").arg(QString::number(pattern.lungs.airSupplyL, 'f', 1)));
        m_breathSum->setProperty("sum", true);
    }
    m_breathSum->setToolTip(tr("used: the air of the largest phrase, from one breath to the next\n"
                               "empty: places where the lungs run out — the note ends early or stays silent.\n"
                               "Add breath marks (Breathe from notes...) or more air to fill them"));
    startSum();
}

void InstrumentEditor::setLungs(bool on)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->lungs.on = on;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, on ? tr("Lungs on") : tr("Lungs off"));
}

void InstrumentEditor::setSpread(bool on)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->spread = on;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, on ? tr("Spread on") : tr("Spread off"));
}

void InstrumentEditor::setAirSupply(double liters)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->lungs.airSupplyL = std::clamp(liters, kLungsMinL, kLungsMaxL);
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Lung capacity %1 l").arg(QString::number(target->lungs.airSupplyL, 'f', 1)));
}

bool InstrumentEditor::breatheFromNotes()
{
    if (m_breathJob != nullptr) return false;
    const Pattern* target = basis();
    if (target == nullptr) return false;
    Instrument instrument;
    if (!fetchInstrument(target->instrument, instrument)) return false;
    InstrumentInfo info = infoOf(instrument);
    if (!info.flow) return false;
    m_breathJob = std::make_unique<BreathJob>();
    BreathJob* job = m_breathJob.get();
    job->basis = m_loop;
    // the thread computes on its own copy: `basis` is kept for the comparison at the end
    job->thread = std::thread([job, loop = m_loop, name = m_pattern, info = std::move(info)] {
        job->result = breathFromNotes(loop, name, info);
        job->done.store(true);
    });
    m_breathButton->setEnabled(false);
    m_breathButton->setText(tr("Breathing..."));
    m_breathMessage->clear();
    m_breathDoneTimer->start();
    return true;
}

void InstrumentEditor::checkBreath()
{
    if (m_sumJob != nullptr && m_sumJob->done.load())
    {
        if (m_sumJob->thread.joinable()) m_sumJob->thread.join();
        const bool unchanged = m_sumJob->basis == m_loop && m_sumJob->pattern == m_pattern && !m_sumStale;
        const BreathSum s = m_sumJob->result;
        NoteGrid::LungsDisplay display;
        display.states = std::move(m_sumJob->states);
        display.ends = std::move(m_sumJob->ends);
        m_sumJob.reset();
        const Pattern* target = basis();
        if (!unchanged)
            startSum();  // changed in the meantime
        else if (target != nullptr && target->lungs.on)
        {
            display.on = true;
            display.full = target->lungs.airSupplyL;
            m_grid->setLungsDisplay(std::move(display));  // 34m-10f-6c
            m_breathSum->setText(tr("Lungs %1 l · used %2 l · %3 empty")
                                     .arg(QString::number(target->lungs.airSupplyL, 'f', 1), QString::number(s.used, 'f', 1))
                                     .arg(s.empty));
            // an empty supply is a finding: red as in the Lungs lane (AZ1-S a)
            m_breathSum->setStyleSheet(s.empty > 0 ? QStringLiteral("color: #c0392b;") : QString());
        }
    }
    if (m_sumJob == nullptr && m_breathJob == nullptr) m_breathDoneTimer->stop();
    if (m_breathJob == nullptr || !m_breathJob->done.load()) return;
    if (m_breathJob->thread.joinable()) m_breathJob->thread.join();
    if (m_sumJob == nullptr) m_breathDoneTimer->stop();
    const bool unchanged = m_breathJob->basis == m_loop;
    const BreathPrefill result = m_breathJob->result;
    m_breathJob.reset();
    m_breathButton->setEnabled(true);
    m_breathButton->setText(tr("Breathe from notes..."));
    if (!unchanged)
    {
        (void)breatheFromNotes();  // changed in the meantime: on the notes as they are now
        return;
    }
    const int placed = result.atGaps + result.inPhrases;
    QString message = placed == 0 ? tr("No breath marks needed")
                                   : tr("%1 breath marks set: %2 at rests, %3 in phrases")
                                         .arg(placed)
                                         .arg(result.atGaps)
                                         .arg(result.inPhrases);
    if (result.withoutRemedy > 0)
        message += tr(" · %1 notes need more air than the lungs hold").arg(result.withoutRemedy);
    m_breathMessage->setText(message);
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return;
    target->timeLanes.breath = result.breath;
    if (fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Breathe from notes"));
}

void InstrumentEditor::waitForBreath()
{
    while (m_breathJob != nullptr || m_sumJob != nullptr)
    {
        if (m_breathJob != nullptr && m_breathJob->thread.joinable()) m_breathJob->thread.join();
        if (m_sumJob != nullptr && m_sumJob->thread.joinable()) m_sumJob->thread.join();
        checkBreath();
    }
}

}  // namespace lumi::loop
