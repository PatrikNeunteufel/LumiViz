/**
 * @file InstrumentEditorBow.cpp
 * @brief Loop: the bow in the grid of the instrument editor — the *Bow* lane, the signs at the notes, the menu
 *        (docs/audio/Instrumente_IC_Konzept.md stage 36-8f; sketch approved, Patrik S321: BO26 a, BO27 a)
 */

#include "loop/InstrumentEditor.hpp"

#include "loop/Articulation.hpp"
#include "loop/BowPlan.hpp"
#include "loop/Instrument.hpp"

#include <QActionGroup>
#include <QKeySequence>
#include <QMenu>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <tuple>

namespace lumi::loop
{

namespace
{

constexpr int kBowSlurs = kLegato | kSlide;

const QColor kRed(226, 75, 74);

/// The number a player gives the string: 1 = the highest.
int numberOf(const BowInfo& bow, int stringIndex)
{
    return static_cast<int>(bow.strings.size()) - stringIndex;
}

bool playsOn(const BowInfo& bow, int stringIndex, int height)
{
    const core_models::BowedStringRange& s = bow.strings[static_cast<std::size_t>(stringIndex)];
    return height >= s.openNote && height <= s.openNote + s.highest;
}

}  // namespace

void NoteGrid::setBow(std::optional<BowInfo> bow)
{
    m_bow = std::move(bow);
    m_bowPlanOf.reset();
    setScroll(m_rollX, m_rollY);  // the lane changes the height of the notes
    update();
}

void NoteGrid::setBowVisible(bool visible)
{
    if (visible == m_bowVisible) return;
    m_bowVisible = visible;
    setScroll(m_rollX, m_rollY);
    update();
}

const BowPlan& NoteGrid::bowPlan() const
{
    static const BowPlan kNone;
    if (!m_bow) return kNone;
    // plan anew only if something changed: painting and the mouse ask often
    if (!m_bowPlanOf || m_bowPlanBpm != m_bpm || m_bowPlanPerBeat != m_perBeat || *m_bowPlanOf != m_pattern)
    {
        Loop loop;
        loop.bpm = m_bpm;
        loop.beatsPerBar = m_beats;
        loop.stepsPerBeat = m_perBeat;
        InstrumentInfo info;
        info.slurs = true;
        info.switchesOverTime = true;
        info.switches = m_coreSwitches;
        info.bow = m_bow;
        m_bowPlan = bowedClip(loop, m_pattern, 1, 0, info).plan;
        m_bowPlanOf = m_pattern;
        m_bowPlanBpm = m_bpm;
        m_bowPlanPerBeat = m_perBeat;
    }
    return m_bowPlan;
}

std::vector<NoteGrid::BowSection> NoteGrid::bowSections() const
{
    std::vector<BowSection> sections;
    const BowPlan& plan = bowPlan();
    const std::vector<Note>& notes = m_pattern.notes;
    if (plan.notes.size() != notes.size()) return sections;
    std::vector<int> heads;
    for (std::size_t i = 0; i < notes.size(); ++i)
        if (plan.notes[i].stroke && !covered(notes[i])) heads.push_back(static_cast<int>(i));
    std::stable_sort(heads.begin(), heads.end(), [&](int a, int b) { return noteStart(notes[static_cast<std::size_t>(a)]) < noteStart(notes[static_cast<std::size_t>(b)]); });
    const double stepMs = 60000.0 / m_bpm / std::max(1, m_perBeat);
    for (std::size_t k = 0; k < heads.size();)
    {
        // the notes of one onset lie under one stroke; its length and its turns are those of the longest
        const double start = noteStart(notes[static_cast<std::size_t>(heads[k])]);
        double end = start;
        int longest = heads[k];
        bool set = false;
        std::size_t next = k;
        for (; next < heads.size() && noteStart(notes[static_cast<std::size_t>(heads[next])]) - start < 1e-9; ++next)
        {
            const auto head = static_cast<std::size_t>(heads[next]);
            set = set || (notes[head].articulations & kBowDirections) != 0;
            double to = start;
            for (int i = heads[next]; i >= 0; i = plan.successors[static_cast<std::size_t>(i)])
                to = std::max(to, noteStart(notes[static_cast<std::size_t>(i)]) + noteDuration(notes[static_cast<std::size_t>(i)]));
            if (to > end) end = to, longest = heads[next];
        }
        if (next < heads.size()) end = std::min(end, noteStart(notes[static_cast<std::size_t>(heads[next])]));
        const BowNote& x = plan.notes[static_cast<std::size_t>(longest)];
        const bool tremolo = (notes[static_cast<std::size_t>(longest)].articulations & kTremolo) != 0;
        bool up = x.direction == Direction::Up;
        double from = start;
        for (const int ms : x.turnsMs)
        {
            const double turn = start + ms / stepMs;
            if (turn >= end) break;
            sections.push_back({longest, from, turn, up, set, tremolo});
            from = turn;
            up = !up;
        }
        sections.push_back({longest, from, end, up, set, tremolo});
        k = next;
    }
    return sections;
}

int NoteGrid::bowStrokeAt(QPoint place) const
{
    if (!m_bow || strumHeight() == 0 || place.x() < kKeyboardWidth || place.y() < strumTop() || place.y() >= lanesTop()) return -1;
    const double position = (place.x() - kKeyboardWidth + m_rollX) / static_cast<double>(stepWidth());
    for (const BowSection& s : bowSections())
        if (position >= s.from && position < s.to) return s.note;
    return -1;
}

bool NoteGrid::setStrokeOf(const std::vector<int>& chosen, int bit)
{
    Pattern fresh = m_pattern;
    for (const int i : chosen)
    {
        Note& note = fresh.notes[static_cast<std::size_t>(i)];
        note.articulations = (note.articulations & ~kBowDirections) | bit;
    }
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, tr("Stroke: %1").arg(bit == kDownBow ? tr("Down") : bit == kUpBow ? tr("Up") : tr("Alternate")));
    return true;
}

bool NoteGrid::setBowStroke(int bit)
{
    if (!m_bow || m_markers.empty() || (bit != 0 && bit != kDownBow && bit != kUpBow)) return false;
    std::vector<int> chosen;
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        if (isMarked(m_pattern.notes[i])) chosen.push_back(static_cast<int>(i));
    return setStrokeOf(chosen, bit);
}

bool NoteGrid::toggleBowStroke(int slot)
{
    const BowPlan& plan = bowPlan();
    if (slot < 0 || slot >= static_cast<int>(plan.notes.size()) || !plan.notes[static_cast<std::size_t>(slot)].stroke) return false;
    // all notes of the onset lie under this stroke: Alternate → Down → Up → Alternate
    const double start = noteStart(m_pattern.notes[static_cast<std::size_t>(slot)]);
    std::vector<int> chosen;
    int now = 0;
    for (std::size_t i = 0; i < plan.notes.size(); ++i)
        if (plan.notes[i].stroke && std::abs(noteStart(m_pattern.notes[i]) - start) < 1e-9)
        {
            chosen.push_back(static_cast<int>(i));
            if (now == 0) now = m_pattern.notes[i].articulations & kBowDirections;
        }
    return setStrokeOf(chosen, now == 0 ? kDownBow : now == kDownBow ? kUpBow : 0);
}

QString NoteGrid::bowStyleName(int bit)
{
    switch (bit)
    {
    case 0: return tr("Arco");
    case kSpiccato: return tr("Spiccato");
    case kTremolo: return tr("Tremolo");
    case kColLegno: return tr("Col legno");
    case kPizzicato: return tr("Pizzicato");
    default: return {};
    }
}

bool NoteGrid::setBowStyle(int bit)
{
    if (!m_bow || m_markers.empty() || bowStyleName(bit).isEmpty()) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.articulations = (note.articulations & ~kBowStyles) | bit;
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, bowStyleName(bit));
    return true;
}

bool NoteGrid::setBowSlur(int bit)
{
    if (!m_bow || m_markers.empty() || (bit != 0 && bit != kLegato && bit != kSlide)) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.articulations = (note.articulations & ~kSlurred) | bit;
    if (fresh.notes == m_pattern.notes) return false;
    apply(fresh, m_markers, bit == 0 ? tr("New stroke") : bit == kLegato ? tr("Legato") : tr("Slide"));
    return true;
}

bool NoteGrid::bowKey(int key)
{
    if (!m_bow || m_markers.empty()) return false;
    const int bit = key == Qt::Key_L ? kLegato : key == Qt::Key_S ? kSlide : key == Qt::Key_P ? kPizzicato : 0;
    if (bit == 0) return false;
    // if all marked ones carry it, it goes away
    bool all = true;
    for (const Note& note : m_pattern.notes)
        if (isMarked(note)) all = all && (note.articulations & bit) != 0;
    (void)(bit == kPizzicato ? setBowStyle(all ? 0 : bit) : setBowSlur(all ? 0 : bit));
    return true;
}

QString NoteGrid::bowAbbreviation(int articulations, bool slurred)
{
    QStringList abbreviation;
    if ((articulations & kSpiccato) != 0) abbreviation << QStringLiteral("Sp");
    if ((articulations & kTremolo) != 0) abbreviation << QStringLiteral("Tr");
    if ((articulations & kColLegno) != 0) abbreviation << QStringLiteral("CL");
    if ((articulations & kPizzicato) != 0) abbreviation << QStringLiteral("Pz");
    if ((articulations & kLegato) != 0 && !slurred) abbreviation << QStringLiteral("L");
    if ((articulations & kSlide) != 0) abbreviation << QStringLiteral("SL");
    return abbreviation.join(QLatin1Char(' '));
}

QString NoteGrid::bowObstacle(int slot) const
{
    const BowPlan& plan = bowPlan();
    if (slot < 0 || slot >= static_cast<int>(plan.notes.size())) return {};
    const BowNote& x = plan.notes[static_cast<std::size_t>(slot)];
    const int kind = m_pattern.notes[static_cast<std::size_t>(slot)].articulations & kBowSlurs;
    QString reason;
    switch (x.obstacle)
    {
    case BowObstacle::Range: return tr("No string plays this pitch — this note stays silent");
    case BowObstacle::NoString: return tr("Every string that plays this note is taken by another one — it sounds beside them");
    case BowObstacle::Reach: return tr("One bow holds only two neighbouring strings — it sounds anyway");
    case BowObstacle::SlurStyle: reason = tr("only arco notes can be bound"); break;
    case BowObstacle::SlurString: reason = tr("no string plays all of these notes"); break;
    case BowObstacle::SlurBroken: reason = tr("the bow has already left the low notes of the broken chord"); break;
    case BowObstacle::Nothing:
        if (kind == 0) return {};
        switch (x.slur)
        {
        case SlurObstacle::NoPrevious: reason = tr("there is no free note before it in its voice"); break;
        case SlurObstacle::Pause: reason = tr("there is a rest of 1 step or more before it"); break;
        case SlurObstacle::Breath: reason = tr("there is a breath mark before it"); break;
        case SlurObstacle::Muted: reason = tr("the instrument does not play this key"); break;
        case SlurObstacle::PreviousMuted: reason = tr("the instrument does not play the key of the note before"); break;
        case SlurObstacle::EndGesture:
        case SlurObstacle::Nothing: return {};
        }
        break;
    }
    return tr("%1 has no effect: %2 — it starts with a new stroke").arg(kind == kSlide ? tr("Slide") : tr("Legato"), reason);
}

QString NoteGrid::strokeText(int slot) const
{
    const BowPlan& plan = bowPlan();
    if (slot < 0 || slot >= static_cast<int>(plan.notes.size())) return {};
    const auto i = static_cast<std::size_t>(slot);
    if (!plan.notes[i].stroke) return {};
    QString text = plan.notes[i].direction == Direction::Up ? tr("Up-bow") : tr("Down-bow");
    if ((m_pattern.notes[i].articulations & kBowDirections) != 0) text += tr(" — set by you");
    if (const auto turns = static_cast<int>(plan.notes[i].turnsMs.size()); turns == 1) text += tr(", the bow turns once");
    else if (turns > 1) text += tr(", the bow turns %1 times").arg(turns);
    return text;
}

QString NoteGrid::bowText(int slot) const
{
    const BowPlan& plan = bowPlan();
    if (slot < 0 || slot >= static_cast<int>(plan.notes.size())) return {};
    const auto i = static_cast<std::size_t>(slot);
    const Note& note = m_pattern.notes[i];
    const BowNote& x = plan.notes[i];
    QStringList rows;
    if (x.stringIndex >= 0)
    {
        QString text = tr("String %1").arg(numberOf(*m_bow, x.stringIndex));
        if (note.stringIndex == x.stringIndex) text += tr(" — set by you");
        else if (note.stringIndex >= 0 && note.stringIndex < static_cast<int>(m_bow->strings.size()))
            text += tr(" (set to string %1, which cannot play it here)").arg(numberOf(*m_bow, note.stringIndex));
        if (const int style = note.articulations & kBowStyles; style != 0) text += QStringLiteral(", ") + bowStyleName(style);
        rows << text;
    }
    if (const QString stroke = strokeText(slot); !stroke.isEmpty()) rows << stroke;
    if (plan.previous[i] >= 0)
    {
        const QString before = toneName(m_pattern.notes[static_cast<std::size_t>(plan.previous[i])].height);
        rows << ((note.articulations & kSlide) != 0 ? tr("Slide from %1: glides into this note").arg(before) : tr("Legato from %1: under the same stroke").arg(before));
    }
    if (x.cut) rows << tr("Broken chord: the bow leaves this note for the two high ones");
    if (x.late) rows << tr("Broken chord: starts after the low notes");
    if (const QString obstacle = bowObstacle(slot); !obstacle.isEmpty()) rows << obstacle;
    return rows.join(QLatin1Char('\n'));
}

int NoteGrid::bowOffset(int slot) const
{
    const BowPlan& plan = bowPlan();
    if (slot < 0 || slot >= static_cast<int>(plan.notes.size()) || !plan.notes[static_cast<std::size_t>(slot)].late) return 0;
    const double stepMs = 60000.0 / m_bpm / std::max(1, m_perBeat);
    return static_cast<int>(std::lround(std::min(plan.notes[static_cast<std::size_t>(slot)].breakMost, kBowBreakMs / stepMs) * stepWidth()));
}

void NoteGrid::drawBowSigns(QPainter& p, int slot, const QRect& r, const QColor& bright)
{
    const BowPlan& plan = bowPlan();
    if (slot >= static_cast<int>(plan.notes.size())) return;
    const Note& note = m_pattern.notes[static_cast<std::size_t>(slot)];
    const BowNote& x = plan.notes[static_cast<std::size_t>(slot)];
    const QFont before = p.font();
    if (!bowObstacle(slot).isEmpty())
    {
        p.setPen(QPen(kRed, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r, 2, 2);
        QFont bold = before;
        bold.setBold(true);
        bold.setPointSizeF(before.pointSizeF() + 2.0);
        p.setFont(bold);
        p.drawText(QRect(r.left() - 12, r.top() - 4, 10, r.height() + 8), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("!"));
        p.setFont(before);
    }
    int left = r.left() + 3;
    if (x.stringIndex >= 0 && note.stringIndex == x.stringIndex && r.width() >= 14)
    {
        // the pin: this string is set by you
        p.setPen(Qt::NoPen);
        p.setBrush(bright);
        p.drawEllipse(QPoint(left + 2, r.top() + 4), 2, 2);
        p.setPen(QPen(bright, 1.2));
        p.drawLine(left + 2, r.top() + 5, left + 2, r.bottom() - 1);
        left += 7;
    }
    QStringList signs;
    if (x.stringIndex >= 0) signs << QString::number(numberOf(*m_bow, x.stringIndex));
    if (const QString abbreviation = bowAbbreviation(note.articulations, plan.previous[static_cast<std::size_t>(slot)] >= 0); !abbreviation.isEmpty()) signs << abbreviation;
    p.setPen(bright);
    p.setBrush(Qt::NoBrush);
    p.drawText(QRect(left, r.top(), std::max(0, r.right() - left), r.height()), Qt::AlignLeft | Qt::AlignVCenter, signs.join(QLatin1Char(' ')));
}

void NoteGrid::drawBowSlursAndTurns(QPainter& p, const QColor& color)
{
    const BowPlan& plan = bowPlan();
    if (plan.notes.size() != m_pattern.notes.size()) return;
    Slurs slurred;
    slurred.previous = plan.previous;
    drawSlurs(p, slurred, color);
    // where the bow turns: an upright line through the note that sounds there
    const double stepMs = 60000.0 / m_bpm / std::max(1, m_perBeat);
    p.setPen(QPen(color, 2.0));
    for (std::size_t head = 0; head < plan.notes.size(); ++head)
        for (const int ms : plan.notes[head].turnsMs)
        {
            const double position = noteStart(m_pattern.notes[head]) + ms / stepMs;
            int i = static_cast<int>(head);
            for (int next = plan.successors[head]; next >= 0 && noteStart(m_pattern.notes[static_cast<std::size_t>(next)]) <= position; next = plan.successors[static_cast<std::size_t>(next)])
                i = next;
            const Note& note = m_pattern.notes[static_cast<std::size_t>(i)];
            if (covered(note)) continue;
            const int x = kKeyboardWidth + static_cast<int>(std::lround(position * stepWidth())) - m_rollX;
            const int y = yOfPitch(note.height);
            p.drawLine(x, y - 2, x, y + rowHeight() + 1);
        }
}

void NoteGrid::drawBowLane(QPainter& p)
{
    if (!m_bow || strumHeight() == 0) return;
    const int y = strumTop(), high = strumHeight();
    const QPalette pal = palette();
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(130);
    QColor own = pal.color(QPalette::Text);
    own.setAlpha(150);
    const QColor set = pal.color(QPalette::Highlight);
    p.setClipping(false);
    p.setFont(font());
    p.setPen(soft);
    p.drawLine(0, y, width(), y);
    p.drawLine(0, y + high - 1, width(), y + high - 1);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    p.drawText(QRect(2, y, kKeyboardWidth - 4, high), Qt::AlignLeft | Qt::AlignVCenter, tr("Bow"));
    p.setClipRect(QRect(kKeyboardWidth, y, viewWidth(), high));
    const auto at = [this](double position) { return kKeyboardWidth + position * stepWidth() - m_rollX; };
    p.setBrush(Qt::NoBrush);
    for (const BowSection& s : bowSections())
    {
        const double from = at(s.from) + 2.0, to = at(s.to) - 3.0;
        if (to < kKeyboardWidth || from > width() || to <= from) continue;
        const QColor color = s.set ? set : own;
        const double line = y + high - 5.0;
        if (s.tremolo)
        {
            QPolygonF zigzag;
            bool top = false;
            for (double x = from; x <= to; x += 3.0, top = !top) zigzag << QPointF(x, top ? y + 7.0 : line);
            p.setPen(QPen(color, 1.3));
            p.drawPolyline(zigzag);
        }
        else
        {
            // down: a box open below, up: a V; below it the line of the stroke
            const double sign = std::min(8.0, to - from), top = y + 5.0, bottom = y + 14.0;
            p.setPen(QPen(color, 1.6));
            if (s.up)
                p.drawPolyline(QPolygonF{QPointF(from + 1, top), QPointF(from + 1 + sign / 2.0, bottom), QPointF(from + 1 + sign, top)});
            else
                p.drawPolyline(QPolygonF{QPointF(from + 1, bottom), QPointF(from + 1, top), QPointF(from + 1 + sign, top), QPointF(from + 1 + sign, bottom)});
            p.setPen(QPen(color, 1.5));
            p.drawLine(QPointF(from, line), QPointF(to, line));
        }
        if (s.set && s.from == noteStart(m_pattern.notes[static_cast<std::size_t>(s.note)]))
        {
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(QPointF(std::min(from + 14.0, to), y + 6.0), 2.2, 2.2);
            p.setBrush(Qt::NoBrush);
        }
    }
    p.setClipping(false);
    p.setFont(font());
}

void NoteGrid::addBowMenu(QMenu& menu)
{
    if (!m_bow) return;
    const bool anything = !m_markers.empty();
    std::vector<std::size_t> marked;
    for (std::size_t i = 0; i < m_pattern.notes.size(); ++i)
        if (isMarked(m_pattern.notes[i])) marked.push_back(i);
    // one choice out of several: checked if all marked notes have it
    const auto entry = [&](QMenu* where, QActionGroup* group, const QString& name, const QString& object, const QKeySequence& key, int mask, int bit, auto choose) {
        QAction* a = where->addAction(name, key, this, choose);
        a->setObjectName(object);
        a->setCheckable(true);
        a->setActionGroup(group);
        a->setChecked(anything && std::all_of(marked.begin(), marked.end(), [&](std::size_t i) { return (m_pattern.notes[i].articulations & mask) == bit; }));
        return a;
    };
    menu.addSeparator();
    QMenu* bowing = menu.addMenu(tr("Bowing"));
    bowing->setObjectName(QStringLiteral("instrumentBowingMenu"));
    bowing->setEnabled(anything);
    auto* styles = new QActionGroup(bowing);
    for (const int bit : {0, static_cast<int>(kSpiccato), static_cast<int>(kTremolo), static_cast<int>(kColLegno), static_cast<int>(kPizzicato)})
        entry(bowing, styles, bowStyleName(bit), QStringLiteral("instrumentBowing%1").arg(bit), bit == kPizzicato ? QKeySequence(Qt::Key_P) : QKeySequence(), kBowStyles, bit,
              [this, bit] { (void)setBowStyle(bit); });

    QMenu* bind = menu.addMenu(tr("Bind to previous"));
    bind->setObjectName(QStringLiteral("instrumentBowBindMenu"));
    bind->setEnabled(anything);
    auto* slurs = new QActionGroup(bind);
    const std::tuple<int, QString, QKeySequence> kinds[] = {
        {0, tr("New stroke"), QKeySequence()}, {kLegato, tr("Legato"), QKeySequence(Qt::Key_L)}, {kSlide, tr("Slide"), QKeySequence(Qt::Key_S)}};
    for (const auto& [bit, name, key] : kinds)
        entry(bind, slurs, name, QStringLiteral("instrumentBowBind%1").arg(bit), key, kBowSlurs, bit, [this, b = bit] { (void)setBowSlur(b); });

    QMenu* stroke = menu.addMenu(tr("Stroke"));
    stroke->setObjectName(QStringLiteral("instrumentBowStrokeMenu"));
    stroke->setEnabled(anything);
    stroke->setToolTipsVisible(true);
    auto* directions = new QActionGroup(stroke);
    const std::pair<int, QString> strokes[] = {{0, tr("Alternate")}, {kDownBow, tr("Down") + QString::fromUtf8("  ⊓")}, {kUpBow, tr("Up") + QStringLiteral("  V")}};
    for (const auto& [bit, name] : strokes)
        entry(stroke, directions, name, QStringLiteral("instrumentBowStroke%1").arg(bit), QKeySequence(), kBowDirections, bit, [this, b = bit] { (void)setBowStroke(b); })
            ->setToolTip(tr("Down and up do not sound different yet"));

    QMenu* stringMenu = menu.addMenu(tr("String"));
    stringMenu->setObjectName(QStringLiteral("instrumentStringMenu"));
    stringMenu->setEnabled(anything);
    auto* choices = new QActionGroup(stringMenu);
    const auto shared = [&](int index) {
        return anything && std::all_of(marked.begin(), marked.end(), [&](std::size_t i) { return m_pattern.notes[i].stringIndex == index; });
    };
    QString autoText = tr("Auto");
    if (const BowPlan& plan = bowPlan(); marked.size() == 1 && plan.notes[marked.front()].stringIndex >= 0)
        autoText = tr("Auto (now %1)").arg(numberOf(*m_bow, plan.notes[marked.front()].stringIndex));
    QAction* automatic = stringMenu->addAction(autoText, this, [this] { (void)setString(-1); });
    automatic->setCheckable(true);
    automatic->setActionGroup(choices);
    automatic->setChecked(shared(-1));
    for (int index = static_cast<int>(m_bow->strings.size()) - 1; index >= 0; --index)
    {
        const bool possible = std::all_of(marked.begin(), marked.end(), [&](std::size_t i) { return playsOn(*m_bow, index, m_pattern.notes[i].height); });
        QString text = QStringLiteral("%1 · %2").arg(numberOf(*m_bow, index)).arg(toneName(m_bow->strings[static_cast<std::size_t>(index)].openNote));
        if (!possible) text += tr(" (not playable)");
        QAction* a = stringMenu->addAction(text, this, [this, index] { (void)setString(index); });
        a->setCheckable(true);
        a->setActionGroup(choices);
        a->setChecked(shared(index));
        a->setEnabled(possible);
    }
}

}  // namespace lumi::loop
