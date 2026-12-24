/**
 * @file ChordDialog.cpp
 * @brief Loop: the dialog *Edit chord* (Saiten_Konzept.md S-T11 a; stage 26e-3, S138)
 */

#include "loop/ChordDialog.hpp"

#include "UI/widgets/OperationHelp.hpp"  // showMenu: can be intercepted in tests
#include "loop/ChordWindow.hpp"      // buildPlayingStyleButtons
#include "loop/Instrument.hpp"         // kOwnPrefix, toneName

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <tuple>

namespace lumi::loop
{

// --- The fretboard for placing dots (N) --------------------------------------

ChordDiagramInput::ChordDiagramInput(QWidget* parent) : ChordDiagramField(parent)
{
    setObjectName(QStringLiteral("chordEditBoard"));
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Click a fret: set or remove the dot · click above the nut: open ○ / not played ×\n"
                  "Right-click a dot: finger 1–4 · drag a dot across strings: barre"));
}

void ChordDiagramInput::paintEvent(QPaintEvent* event)
{
    ChordDiagramField::paintEvent(event);
    if (!chord().isChordDiagram())
    {
        if (!m_cursorTone) return;
        QPainter p(this);
        p.setPen(QPen(QColor(0xD8, 0x5A, 0x30), 1.2, Qt::DashLine));
        p.drawRect(keyboardPlacement().key(*m_cursorTone).adjusted(1, 1, -1, -1));
        return;
    }
    if (!m_cursor) return;
    // the field under the mouse, dashed (S-T11 a N)
    const ChordDiagramPlacement l = placement();
    const double r = l.radius() * 1.35;
    const QPointF center = m_cursor->fret == 0 ? l.top(m_cursor->stringIndex) : l.point(m_cursor->stringIndex, m_cursor->fret);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0xD8, 0x5A, 0x30), 1.2, Qt::DashLine));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(center.x() - r, center.y() - r, 2 * r, 2 * r), 3, 3);
}

void ChordDiagramInput::mousePressEvent(QMouseEvent* event)
{
    if (!chord().isChordDiagram())
    {
        if (event->button() == Qt::LeftButton) m_pressTone = keyboardPlacement().toneAt(event->position());
        return;
    }
    const std::optional<ChordDiagramPlacement::Match> t = placement().hits(event->position());
    if (!t) return;
    if (event->button() == Qt::RightButton)
    {
        if (t->fret > 0 && chord().frets[static_cast<std::size_t>(t->stringIndex)] == t->fret)
            Q_EMIT fingerRequested(t->stringIndex, event->globalPosition().toPoint());
        return;
    }
    if (event->button() == Qt::LeftButton) m_press = t;
}

void ChordDiagramInput::mouseMoveEvent(QMouseEvent* event)
{
    if (!chord().isChordDiagram())
    {
        const std::optional<int> tone = keyboardPlacement().toneAt(event->position());
        if (tone != m_cursorTone)
        {
            m_cursorTone = tone;
            update();
        }
        return;
    }
    const std::optional<ChordDiagramPlacement::Match> t = placement().hits(event->position());
    if (t != m_cursor)
    {
        m_cursor = t;
        update();
    }
}

void ChordDiagramInput::mouseReleaseEvent(QMouseEvent* event)
{
    if (!chord().isChordDiagram())
    {
        const std::optional<int> pressure = m_pressTone;
        m_pressTone.reset();
        if (event->button() == Qt::LeftButton && pressure && keyboardPlacement().toneAt(event->position()) == pressure)
            Q_EMIT toneClicked(*pressure);
        return;
    }
    if (event->button() != Qt::LeftButton || !m_press) return;
    const ChordDiagramPlacement::Match pressure = *m_press;
    m_press.reset();
    const std::optional<ChordDiagramPlacement::Match> release = placement().hits(event->position());
    if (!release) return;
    // dragged from a dot across other strings: a barre on its fret
    const bool fromPoint = pressure.fret > 0 && chord().frets[static_cast<std::size_t>(pressure.stringIndex)] == pressure.fret;
    if (fromPoint && release->stringIndex != pressure.stringIndex)
    {
        Q_EMIT barreDragged(pressure.stringIndex, release->stringIndex, pressure.fret);
        return;
    }
    if (*release != pressure) return;  // released elsewhere: nothing
    if (pressure.fret == 0)
        Q_EMIT topClicked(pressure.stringIndex);
    else
        Q_EMIT fretClicked(pressure.stringIndex, pressure.fret);
}

void ChordDiagramInput::leaveEvent(QEvent* event)
{
    m_cursor.reset();
    m_cursorTone.reset();
    update();
    ChordDiagramField::leaveEvent(event);
}

// --- The dialog ----------------------------------------------------------------

ChordDialog::ChordDialog(const Chord& chordTemplate, const StringSet& strings, const Strum& strum, int stepsPerBeat,
                           ChordPlayingStyle playingStyle, QWidget* parent, int lowest)
    : QDialog(parent), m_chord(chordTemplate), m_strings(strings), m_strum(strum), m_perBeat(std::max(1, stepsPerBeat)),
      m_playingStyle(playingStyle), m_lowest(lowest)
{
    // the keyboard of a voicing: three octaves from the C one octave below the lowest tone
    m_keyboardFrom = std::max(12, m_lowest - (m_lowest % 12) - 12);
    setObjectName(QStringLiteral("chordEditDialog"));
    if (chordTemplate.name.startsWith(QLatin1String(kOwnPrefix)))
        m_ownName = chordTemplate.name.mid(static_cast<int>(qstrlen(kOwnPrefix)));
    setWindowTitle(m_ownName.isEmpty() ? tr("New chord — your chords") : tr("Edit chord — your chords"));
    sanitizeChord(m_chord);
    m_first = chordDiagramWindow(m_chord).first;

    // O: the dialog's own undo
    auto* undoShortcut = new QShortcut(QKeySequence::Undo, this);
    connect(undoShortcut, &QShortcut::activated, this, [this] { (void)undo(); });
    auto* before = new QShortcut(QKeySequence::Redo, this);
    connect(before, &QShortcut::activated, this, [this] { (void)redo(); });

    auto* outer = new QVBoxLayout(this);
    auto* center = new QHBoxLayout;
    outer->addLayout(center, 1);

    // I, N, J: the fretboard on the left
    auto* left = new QVBoxLayout;
    m_tuning = new QLabel(this);
    m_tuning->setObjectName(QStringLiteral("chordEditTuning"));
    m_tuning->setEnabled(false);
    QStringList tones;
    for (const int tone : m_chord.emptyStrings) tones << toneName(tone);
    m_tuning->setText(isVoicing() ? tr("Voicing — no strings")
                                     : tr("%1 · capo %2").arg(tones.join(QLatin1Char(' '))).arg(m_strings.capo));
    m_tuning->setToolTip(tr("The tuning is fixed: a chord shape belongs to one tuning"));
    left->addWidget(m_tuning);
    m_input = new ChordDiagramInput(this);
    left->addWidget(m_input, 1);
    {
        auto* series = new QHBoxLayout;
        m_firstName = new QLabel(isVoicing() ? tr("Keyboard from") : tr("First fret"), this);
        series->addWidget(m_firstName);
        auto* lowerButton = new QPushButton(QStringLiteral("‹"), this);
        lowerButton->setObjectName(QStringLiteral("chordEditFretDown"));
        lowerButton->setMaximumWidth(30);
        m_firstText = new QLabel(this);
        m_firstText->setObjectName(QStringLiteral("chordEditFirstFret"));
        m_firstText->setMinimumWidth(22);
        m_firstText->setAlignment(Qt::AlignCenter);
        auto* higher = new QPushButton(QStringLiteral("›"), this);
        higher->setObjectName(QStringLiteral("chordEditFretUp"));
        higher->setMaximumWidth(30);
        series->addWidget(lowerButton);
        series->addWidget(m_firstText);
        series->addWidget(higher);
        series->addStretch(1);
        left->addLayout(series);
        connect(lowerButton, &QPushButton::clicked, this, [this] {
            if (isVoicing())
                setKeyboardFrom(m_keyboardFrom - 12);
            else
                setFirstFret(m_first - 1);
        });
        connect(higher, &QPushButton::clicked, this, [this] {
            if (isVoicing())
                setKeyboardFrom(m_keyboardFrom + 12);
            else
                setFirstFret(m_first + 1);
        });
    }
    center->addLayout(left);

    // K, L, M, N: the fields on the right
    auto* right = new QVBoxLayout;
    auto* fields = new QFormLayout;
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("chordEditTitle"));
    m_title->setPlaceholderText(tr("C, Am7, C/E"));
    m_rootNote = new QComboBox(this);
    m_rootNote->setObjectName(QStringLiteral("chordEditRoot"));
    for (int i = 0; i < 12; ++i) m_rootNote->addItem(rootNoteNames().at(i), i);
    m_kind = new QComboBox(this);
    m_kind->setObjectName(QStringLiteral("chordEditType"));
    m_kind->setEditable(true);
    m_kind->setToolTip(tr("The chord type, as the gallery sorts it; your own name is allowed"));
    for (const ChordKind& kind : chordKinds()) m_kind->addItem(kind.name);
    m_description = new QLineEdit(this);
    m_description->setObjectName(QStringLiteral("chordEditDescription"));
    m_description->setPlaceholderText(tr("Position 1, open"));
    {
        auto* rootNoteAndKind = new QHBoxLayout;
        rootNoteAndKind->addWidget(m_rootNote);
        rootNoteAndKind->addWidget(new QLabel(tr("Type"), this));
        rootNoteAndKind->addWidget(m_kind, 1);
        fields->addRow(tr("Title"), m_title);
        fields->addRow(tr("Root"), rootNoteAndKind);
        fields->addRow(tr("Description"), m_description);
    }
    right->addLayout(fields);
    m_tones = new QLabel(this);
    m_tones->setObjectName(QStringLiteral("chordEditNotes"));
    m_tones->setEnabled(false);
    right->addWidget(m_tones);
    {
        auto* series = new QHBoxLayout;
        m_suggestion = new QLabel(this);
        m_suggestion->setObjectName(QStringLiteral("chordEditSuggestion"));
        m_suggestion->setStyleSheet(QStringLiteral("QLabel { color: #3B6D11; }"));
        m_takeName = new QPushButton(tr("Use name"), this);
        m_takeName->setObjectName(QStringLiteral("chordEditUseName"));
        m_takeName->setToolTip(tr("Set root, type and title from what the notes sound like"));
        series->addWidget(m_suggestion);
        series->addWidget(m_takeName);
        series->addStretch(1);
        right->addLayout(series);
        connect(m_takeName, &QPushButton::clicked, this, [this] { (void)applySuggestion(); });
    }
    {
        auto* series = new QHBoxLayout;
        m_playingStyles = buildPlayingStyleButtons(this, series);
        m_play = new QPushButton(tr("Play"), this);
        m_play->setObjectName(QStringLiteral("chordPlay"));
        series->addWidget(m_play);
        connect(m_play, &QPushButton::clicked, this, [this] { (void)audition(); });
        // a voicing sounds at once without strings: one button instead of the playing styles (S-T14 a G)
        m_play->setVisible(isVoicing());
        for (QAbstractButton* button : m_playingStyles->buttons()) button->setVisible(!isVoicing());
        series->addStretch(1);
        right->addLayout(series);
        if (QAbstractButton* button = m_playingStyles->button(static_cast<int>(m_playingStyle))) button->setChecked(true);
        connect(m_playingStyles, &QButtonGroup::idClicked, this,
                [this](int id) { setPlayingStyle(static_cast<ChordPlayingStyle>(id), true); });
    }
    auto* operation = new QLabel(isVoicing() ? tr("Click a key: add or remove the note")
                                              : tr("Click a fret: set or remove the dot · click above the nut: open ○ / not played × · "
                                                   "right-click a dot: finger · drag a dot across strings: barre"),
                                 this);
    operation->setEnabled(false);
    operation->setWordWrap(true);
    right->addWidget(operation);
    right->addStretch(1);
    center->addLayout(right, 1);

    // O, P: at the bottom
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("chordEditHint"));
    m_hint->setStyleSheet(QStringLiteral("QLabel { color: #A32D2D; }"));
    m_hint->hide();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Save)->setObjectName(QStringLiteral("chordEditSave"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { (void)save(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* bottom = new QHBoxLayout;
    auto* undoHint = new QLabel(tr("Ctrl+Z / Ctrl+Y in the dialog"), this);
    undoHint->setEnabled(false);
    bottom->addWidget(undoHint);
    bottom->addStretch(1);
    bottom->addWidget(m_hint);
    bottom->addWidget(buttons);
    outer->addLayout(bottom);

    // the fields from the preset
    m_title->setText(chordTemplate.title);
    m_rootNote->setCurrentIndex(m_chord.rootNote);
    m_kind->setCurrentText(m_chord.kind);
    m_description->setText(chordTemplate.description);

    connect(m_input, &ChordDiagramInput::fretClicked, this, &ChordDialog::clickFret);
    connect(m_input, &ChordDiagramInput::topClicked, this, &ChordDialog::clickTop);
    connect(m_input, &ChordDiagramInput::fingerRequested, this, &ChordDialog::askFinger);
    connect(m_input, &ChordDiagramInput::barreDragged, this, &ChordDialog::dragBarre);
    connect(m_input, &ChordDiagramInput::toneClicked, this, &ChordDialog::clickTone);
    if (isVoicing()) m_input->setToolTip(tr("Click a key: add or remove the note"));
    resize(560, 360);
    showState();
}

void ChordDialog::change(const Chord& fresh, int lowest)
{
    if (fresh.frets == m_chord.frets && fresh.finger == m_chord.finger && fresh.barre == m_chord.barre &&
        fresh.intervals == m_chord.intervals && lowest == m_lowest)
        return;
    m_undoStack.emplace_back(m_chord, m_lowest);
    m_before.clear();
    m_chord.frets = fresh.frets;
    m_chord.finger = fresh.finger;
    m_chord.barre = fresh.barre;
    m_chord.intervals = fresh.intervals;
    m_lowest = lowest;
    m_hint->hide();
    showState();
}

void ChordDialog::clickFret(int stringIndex, int fret)
{
    Chord fresh = m_chord;
    togglePoint(fresh, stringIndex, fret);
    change(fresh, m_lowest);
}

void ChordDialog::clickTop(int stringIndex)
{
    Chord fresh = m_chord;
    toggleOpenString(fresh, stringIndex);
    change(fresh, m_lowest);
}

void ChordDialog::selectFinger(int stringIndex, int finger)
{
    Chord fresh = m_chord;
    setFinger(fresh, stringIndex, finger);
    change(fresh, m_lowest);
}

void ChordDialog::dragBarre(int from, int to, int fret)
{
    Chord fresh = m_chord;
    setBarre(fresh, from, to, fret);
    change(fresh, m_lowest);
}

void ChordDialog::clickTone(int pitch)
{
    Chord fresh = m_chord;
    int lowest = m_lowest;
    toggleVoicingTone(fresh, lowest, pitch);
    change(fresh, lowest);
}

void ChordDialog::setKeyboardFrom(int tone)
{
    const int fresh = std::clamp(tone - (((tone % 12) + 12) % 12), 12, kPitchMax - 35);
    if (fresh == m_keyboardFrom) return;
    m_keyboardFrom = fresh;
    showState();
}

void ChordDialog::askFinger(int stringIndex, QPoint global)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("chordFingerMenu"));
    const int now = m_chord.finger[static_cast<std::size_t>(stringIndex)];
    for (int f = 0; f <= 4; ++f)
    {
        QAction* a = menu.addAction(f == 0 ? tr("No finger") : tr("Finger %1").arg(f));
        a->setCheckable(true);
        a->setChecked(f == now);
        connect(a, &QAction::triggered, this, [this, stringIndex, f] { selectFinger(stringIndex, f); });
    }
    lumi::ui::showMenu(menu, global);
}

void ChordDialog::setFirstFret(int fret)
{
    const int fresh = std::clamp(fret, 1, kFretsMax - kFretsInDialog + 1);
    if (fresh == m_first) return;
    m_first = fresh;
    showState();
}

bool ChordDialog::undo()
{
    if (m_undoStack.empty()) return false;
    m_before.emplace_back(m_chord, m_lowest);
    std::tie(m_chord, m_lowest) = m_undoStack.back();
    m_undoStack.pop_back();
    showState();
    return true;
}

bool ChordDialog::redo()
{
    if (m_before.empty()) return false;
    m_undoStack.emplace_back(m_chord, m_lowest);
    std::tie(m_chord, m_lowest) = m_before.back();
    m_before.pop_back();
    showState();
    return true;
}

void ChordDialog::setTitle(const QString& title)
{
    m_title->setText(title);
}

void ChordDialog::setRootNote(int rootNote)
{
    m_rootNote->setCurrentIndex(((rootNote % 12) + 12) % 12);
}

void ChordDialog::setKind(const QString& kind)
{
    m_kind->setCurrentText(kind);
}

void ChordDialog::setDescription(const QString& text)
{
    m_description->setText(text);
}

std::optional<ChordName> ChordDialog::suggestion() const
{
    StringSet empty;
    empty.openNote = m_chord.emptyStrings;
    std::vector<int> pitches;
    if (const auto tones = isVoicing() ? tonesOfVoicing(m_chord, m_lowest) : tonesOfChordDiagram(m_chord, empty))
        for (const ChordTone& t : *tones) pitches.push_back(t.pitch);
    return detectChord(pitches);
}

bool ChordDialog::applySuggestion()
{
    const std::optional<ChordName> name = suggestion();
    if (!name) return false;
    m_rootNote->setCurrentIndex(name->rootNote);
    m_kind->setCurrentText(chordKindText(*name));
    m_title->setText(chordSymbol(*name));
    return true;
}

bool ChordDialog::audition()
{
    const Pattern notes = chordForListening(m_chord, m_strings, m_strum, m_playingStyle, m_perBeat, m_lowest);
    if (notes.notes.empty()) return false;
    Q_EMIT previewRequested(notes);
    return true;
}

void ChordDialog::setPlayingStyle(ChordPlayingStyle kind, bool withAudition)
{
    const bool different = kind != m_playingStyle;
    m_playingStyle = kind;
    if (QAbstractButton* button = m_playingStyles->button(static_cast<int>(kind)); button != nullptr && !button->isChecked())
        button->setChecked(true);
    if (different) Q_EMIT playingStyleSelected(kind);
    if (withAudition) (void)audition();
}

bool ChordDialog::save()
{
    const bool isPlaying = isVoicing() ? !m_chord.intervals.empty()
                                     : std::any_of(m_chord.frets.begin(), m_chord.frets.end(), [](int b) { return b >= 0; });
    if (!isPlaying)
    {
        m_hint->setText(isVoicing() ? tr("Set at least one note") : tr("Set at least one string to play"));
        m_hint->show();
        return false;
    }
    Chord done = m_chord;
    done.rootNote = m_rootNote->currentIndex();
    done.kind = m_kind->currentText().trimmed().isEmpty() ? QStringLiteral("major") : m_kind->currentText().trimmed();
    done.title = m_title->text().trimmed();
    if (done.title.isEmpty())
        done.title = chordSymbol(ChordName{done.rootNote, done.kind, -1});  // without a title: the symbol
    done.description = m_description->text().trimmed();
    done.origin.clear();  // drawn by the user (S-T4 a: only presets carry `computed`)
    const QString name = m_ownName.isEmpty() ? freeChordName(done.title) : m_ownName;
    const QString file = ownChordFile(name);
    if (file.isEmpty() || !saveChord(file, done))
    {
        m_hint->setText(tr("Could not write %1").arg(file.isEmpty() ? name : file));
        m_hint->show();
        return false;
    }
    m_saved = QLatin1String(kOwnPrefix) + name;
    accept();
    return true;
}

QString ChordDialog::hint() const
{
    return m_hint->isVisibleTo(this) ? m_hint->text() : QString();
}

void ChordDialog::showState()
{
    m_input->setChord(m_chord, m_lowest);
    m_input->setDiagramWindow(ChordDiagramWindow{m_first, kFretsInDialog});
    m_input->setKeyboard(std::make_pair(m_keyboardFrom, m_keyboardFrom + 35));
    m_firstText->setText(isVoicing() ? toneName(m_keyboardFrom) : QString::number(m_first));
    QStringList names;
    if (const auto tones = isVoicing() ? tonesOfVoicing(m_chord, m_lowest) : tonesOfChordDiagram(m_chord, m_strings))
        for (const ChordTone& t : *tones) names << toneName(t.pitch);
    m_tones->setText(names.isEmpty() ? (isVoicing() ? tr("Notes: none — click a key") : tr("Notes: none — set a string to play"))
                                     : tr("Notes: %1").arg(names.join(QLatin1Char(' '))));
    const std::optional<ChordName> name = suggestion();
    m_suggestion->setText(name ? tr("sounds like: %1").arg(chordSymbol(*name)) : QString());
    m_suggestion->setVisible(name.has_value());
    m_takeName->setVisible(name.has_value());
}

}  // namespace lumi::loop
