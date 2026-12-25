/**
 * @file ChordWindow.cpp
 * @brief Loop: the window *Chords* (Saiten_Konzept.md S-T8 a to S-T10 a, S-T12 b; stage 26e-2, S138)
 */

#include "loop/ChordWindow.hpp"

#include "UI/widgets/OperationHelp.hpp"  // executeDialog: can be intercepted in tests
#include "loop/ChordDialog.hpp"
#include "loop/ChordDiagramImage.hpp"
#include "loop/Instrument.hpp"  // kOwnPrefix, toneName
#include "core/Language.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDrag>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

const char* const kFavorites = "chordWindow/favorites";
const char* const kMostRecent = "chordWindow/recent";
const char* const kPlayingStyle = "chordWindow/playAs";
const char* const kGeometry = "chordWindow/geometry";

constexpr int kFolderRole = Qt::UserRole + 1;

bool ownChord(const QString& ref)
{
    return ref.startsWith(QLatin1String(kOwnPrefix));
}

bool& rememberPlayingStyle()
{
    static bool on = true;
    return on;
}

const QString kFolderFavorites = QStringLiteral("favorites");
const QString kFolderMostRecent = QStringLiteral("recent");
const QString kFolderOwn = QStringLiteral("own");

QString rootNoteFolder(int rootNote)
{
    return QStringLiteral("root:%1").arg(rootNote);
}

QString kindFolder(int rootNote, const QString& kind)
{
    return QStringLiteral("root:%1:%2").arg(rootNote).arg(kind);
}

/// Where a type stands in the order: the types of the table in their order,
/// after them all others (slash, `old`, `7sg`).
/// Where a position of a voicing stands in its group: root position, inversions, open.
int rankOfPlacement(const Chord& chord)
{
    static const QStringList kOrder = {QStringLiteral("root"),     QStringLiteral("1st inv."), QStringLiteral("2nd inv."),
                                       QStringLiteral("3rd inv."), QStringLiteral("open"),     QStringLiteral("drop 2")};
    const qsizetype slot = chord.isChordDiagram() ? -1 : kOrder.indexOf(placementText(chord));
    return slot < 0 ? static_cast<int>(kOrder.size()) : static_cast<int>(slot);
}

int rankOfKind(const QString& kind)
{
    const std::vector<ChordKind>& kinds = chordKinds();
    for (std::size_t i = 0; i < kinds.size(); ++i)
        if (kinds[i].name == kind) return static_cast<int>(i);
    return static_cast<int>(kinds.size());
}

bool kindBefore(const QString& a, const QString& b)
{
    const int ra = rankOfKind(a);
    const int rb = rankOfKind(b);
    return ra != rb ? ra < rb : a < b;
}

/// The header of a group: "C major", "C minor", otherwise the chord symbol ("C7", "C/E").
QString headerOf(const Chord& chord)
{
    const QString tone = rootNoteNames().at(chord.rootNote);
    if (chord.kind == QLatin1String("major")) return tone + QStringLiteral(" major");
    if (chord.kind == QLatin1String("minor")) return tone + QStringLiteral(" minor");
    return chord.title;
}

QString toneList(const std::vector<int>& pitchClasses)
{
    QStringList names;
    for (const int k : pitchClasses) names << rootNoteNames().at(k);
    return names.join(QStringLiteral(", "));
}

}  // namespace

// --- the gallery (D) ---------------------------------------------------------

ChordGallery::ChordGallery(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("chordGallery"));
    setMouseTracking(false);
}

void ChordGallery::setGroups(std::vector<Group> groups)
{
    m_groups = std::move(groups);
    arrange();
    update();
}

void ChordGallery::setSelected(const QString& ref)
{
    m_selected = ref;
    update();
}

const Chord* ChordGallery::chordOf(const QString& ref) const
{
    for (const Group& g : m_groups)
        for (const Chord& a : g.chords)
            if (a.name == ref) return &a;
    return nullptr;
}

void ChordGallery::arrange()
{
    m_slots.clear();
    const int columns = std::max(1, (width() - 2 * kBorder) / kCellWidth);
    int y = kBorder;
    for (std::size_t g = 0; g < m_groups.size(); ++g)
    {
        m_slots.push_back({QRect(kBorder, y, std::max(1, width() - 2 * kBorder), kHeaderHeight), static_cast<int>(g), -1});
        y += kHeaderHeight;
        const int number = static_cast<int>(m_groups[g].chords.size());
        for (int i = 0; i < number; ++i)
            m_slots.push_back({QRect(kBorder + (i % columns) * kCellWidth, y + (i / columns) * kCellHeight, kCellWidth,
                                       kCellHeight),
                                 static_cast<int>(g), i});
        y += ((number + columns - 1) / columns) * kCellHeight + 4;
    }
    const int pitch = y + kBorder;
    if (minimumHeight() != pitch) setMinimumHeight(pitch);  // in the scroll area: as high as the content
}

QRect ChordGallery::cell(const QString& ref) const
{
    for (const Slot& p : m_slots)
        if (p.chord >= 0 && m_groups[static_cast<std::size_t>(p.group)].chords[static_cast<std::size_t>(p.chord)].name == ref)
            return p.rectangle;
    return {};
}

QString ChordGallery::refAt(QPoint place) const
{
    for (const Slot& p : m_slots)
        if (p.chord >= 0 && p.rectangle.contains(place))
            return m_groups[static_cast<std::size_t>(p.group)].chords[static_cast<std::size_t>(p.chord)].name;
    return {};
}

void ChordGallery::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), palette().color(QPalette::Base));
    QColor pale = palette().color(QPalette::Text);
    pale.setAlpha(150);
    QFont bold = font();
    bold.setBold(true);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.0, font().pointSizeF() * 0.85));
    for (const Slot& slot : m_slots)
    {
        const Group& g = m_groups[static_cast<std::size_t>(slot.group)];
        if (slot.chord < 0)
        {
            p.setFont(bold);
            p.setPen(palette().color(QPalette::Text));
            p.drawText(slot.rectangle.adjusted(2, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, g.title);
            continue;
        }
        const Chord& a = g.chords[static_cast<std::size_t>(slot.chord)];
        const QRect r = slot.rectangle.adjusted(2, 2, -2, -2);
        if (a.name == m_selected)
        {
            QColor choice = palette().color(QPalette::Highlight);
            choice.setAlpha(60);
            p.setPen(QPen(palette().color(QPalette::Highlight), 1.5));
            p.setBrush(choice);
            p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
        }
        const QRectF image(r.left() + (r.width() - kImageWidth) / 2.0, r.top() + 1, kImageWidth, kImageHeight);
        drawChordImage(p, image, a, a.isChordDiagram() ? 0 : defaultLowest(a, m_octave), ChordDiagramSize::Small, palette());
        p.setFont(tiny);
        p.setPen(palette().color(QPalette::Text));
        const int row = p.fontMetrics().height();
        p.drawText(QRect(r.left(), static_cast<int>(image.bottom()) + 1, r.width(), row), Qt::AlignHCenter | Qt::AlignTop,
                   p.fontMetrics().elidedText(gallerySymbol(a), Qt::ElideRight, r.width()));
        p.setPen(pale);
        p.drawText(QRect(r.left(), static_cast<int>(image.bottom()) + 1 + row, r.width(), row),
                   Qt::AlignHCenter | Qt::AlignTop, trTable(placementText(a)));
    }
}

void ChordGallery::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    const QString ref = refAt(event->position().toPoint());
    m_press = event->position().toPoint();
    m_pressRef = ref;
    // marking goes through the window (it selects and resets the shift)
    if (!ref.isEmpty()) Q_EMIT clicked(ref);
}

void ChordGallery::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton) || m_pressRef.isEmpty()) return;
    if ((event->position().toPoint() - m_press).manhattanLength() < QApplication::startDragDistance()) return;
    const QString ref = m_pressRef;
    m_pressRef.clear();
    Q_EMIT dragRequested(ref);
}

void ChordGallery::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QString ref = refAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && !ref.isEmpty()) Q_EMIT activated(ref);
}

void ChordGallery::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

bool ChordGallery::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip)
    {
        auto* help = static_cast<QHelpEvent*>(event);
        const Chord* a = chordOf(refAt(help->pos()));
        if (a == nullptr)
            QToolTip::hideText();
        else
            QToolTip::showText(help->globalPos(), QStringLiteral("%1 · %2").arg(a->title, a->description), this);
        return true;
    }
    return QWidget::event(event);
}

QButtonGroup* buildPlayingStyleButtons(QWidget* parent, QHBoxLayout* series)
{
    auto* group = new QButtonGroup(parent);
    group->setExclusive(true);
    const struct
    {
        ChordPlayingStyle kind;
        const char* character;
        const char* name;
        const char* help;
    } kSymbols[] = {
        {ChordPlayingStyle::Down, "↓", "chordPlayDown", QT_TRANSLATE_NOOP("lumi::loop::ChordWindow", "Down — a click in the gallery plays this")},
        {ChordPlayingStyle::Up, "↑", "chordPlayUp", QT_TRANSLATE_NOOP("lumi::loop::ChordWindow", "Up")},
        {ChordPlayingStyle::DownUp, "↓↑", "chordPlayDownUp", QT_TRANSLATE_NOOP("lumi::loop::ChordWindow", "Down-up: down, then up half a beat later")},
        {ChordPlayingStyle::Together, "=", "chordPlayTogether", QT_TRANSLATE_NOOP("lumi::loop::ChordWindow", "Together: all strings at once")},
    };
    for (const auto& s : kSymbols)
    {
        auto* button = new QToolButton(parent);
        button->setObjectName(QLatin1String(s.name));
        button->setText(QString::fromUtf8(s.character));
        button->setCheckable(true);
        button->setMinimumWidth(30);
        button->setToolTip(ChordWindow::tr(s.help) + ChordWindow::tr("\nThe choice stays for the next clicks"));
        group->addButton(button, static_cast<int>(s.kind));
        series->addWidget(button);
    }
    return group;
}

// --- The window ----------------------------------------------------------------

void ChordWindow::setRememberPlayingStyle(bool on)
{
    rememberPlayingStyle() = on;
}

ChordWindow::ChordWindow(QWidget* parent) : QWidget(parent, Qt::Window)
{
    setObjectName(QStringLiteral("chordWindow"));
    setWindowTitle(tr("Chords"));

    // Ctrl+Z / Ctrl+Y: the window is one of its own (like Instruments, Z1 a)
    auto* back = new QShortcut(QKeySequence::Undo, this);
    connect(back, &QShortcut::activated, this, &ChordWindow::undo);
    auto* before = new QShortcut(QKeySequence::Redo, this);
    connect(before, &QShortcut::activated, this, &ChordWindow::redo);

    auto* outer = new QVBoxLayout(this);
    // A: for whom
    m_targetRow = new QLabel(this);
    m_targetRow->setObjectName(QStringLiteral("chordTarget"));
    m_targetRow->setEnabled(false);
    outer->addWidget(m_targetRow);
    // B: search, type
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("chordSearch"));
    m_search->setPlaceholderText(tr("Search: Cm7, sus, C/E"));
    m_search->setClearButtonEnabled(true);
    m_search->setToolTip(tr("Searches all chords for this tuning: name, type and position"));
    m_kind = new QComboBox(this);
    m_kind->setObjectName(QStringLiteral("chordType"));
    m_kind->setMinimumWidth(110);
    m_kind->setToolTip(tr("Show only chords of this type"));
    {
        auto* series = new QHBoxLayout;
        series->addWidget(m_search, 1);
        series->addWidget(new QLabel(tr("Type"), this));
        series->addWidget(m_kind);
        outer->addLayout(series);
    }
    // C and D: tree and gallery
    auto* division = new QSplitter(Qt::Horizontal, this);
    m_tree = new QTreeWidget(division);
    m_tree->setObjectName(QStringLiteral("chordFolders"));
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setUniformRowHeights(true);
    m_scrollArea = new QScrollArea(division);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_gallery = new ChordGallery(m_scrollArea);
    m_scrollArea->setWidget(m_gallery);
    division->addWidget(m_tree);
    division->addWidget(m_scrollArea);
    division->setStretchFactor(0, 0);
    division->setStretchFactor(1, 1);
    division->setSizes({170, 470});
    outer->addWidget(division, 1);

    // E, F, G: the bar
    auto* bar = new QHBoxLayout;
    m_field = new ChordDiagramField(this);
    m_field->setFixedSize(120, 140);
    bar->addWidget(m_field);
    auto* center = new QVBoxLayout;
    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("chordTitle"));
    m_title->setTextFormat(Qt::RichText);
    m_tones = new QLabel(this);
    m_tones->setObjectName(QStringLiteral("chordNotes"));
    m_tones->setEnabled(false);
    m_computed = new QLabel(tr("computed"), this);
    m_computed->setObjectName(QStringLiteral("chordComputed"));
    m_computed->setToolTip(tr("No source has this tuning: the fingering is computed by a fixed rule\n"
                               "(chord tones only, root in the bass, at most four frets)"));
    m_computed->setStyleSheet(QStringLiteral("QLabel { color: #854F0B; }"));
    m_unusual = new QLabel(this);
    m_unusual->setObjectName(QStringLiteral("chordUnusual"));
    m_unusual->setToolTip(tr("This position from the source plays notes outside its chord type"));
    m_unusual->setStyleSheet(QStringLiteral("QLabel { color: #A32D2D; }"));
    m_lower = new QPushButton(tr("−1 fret"), this);
    m_lower->setObjectName(QStringLiteral("chordMoveDown"));
    m_lower->setToolTip(tr("Move the shape one fret toward the nut"));
    m_higher = new QPushButton(tr("+1 fret"), this);
    m_higher->setObjectName(QStringLiteral("chordMoveUp"));
    m_higher->setToolTip(tr("Move the shape one fret up the neck; open strings are fretted along"));
    center->addWidget(m_title);
    center->addWidget(m_tones);
    {
        auto* character = new QHBoxLayout;
        character->addWidget(m_computed);
        character->addWidget(m_unusual);
        character->addStretch(1);
        center->addLayout(character);
    }
    {
        auto* shiftRow = new QHBoxLayout;
        m_shiftText = new QLabel(tr("Move"), this);
        m_shiftText->setObjectName(QStringLiteral("chordMoveLabel"));
        m_octaveLower = new QPushButton(tr("−8va"), this);
        m_octaveLower->setObjectName(QStringLiteral("chordOctaveDown"));
        m_octaveLower->setToolTip(tr("The whole voicing one octave down"));
        m_octaveHigher = new QPushButton(tr("+8va"), this);
        m_octaveHigher->setObjectName(QStringLiteral("chordOctaveUp"));
        m_octaveHigher->setToolTip(tr("The whole voicing one octave up"));
        shiftRow->addWidget(m_shiftText);
        shiftRow->addWidget(m_lower);
        shiftRow->addWidget(m_higher);
        shiftRow->addWidget(m_octaveLower);
        shiftRow->addWidget(m_octaveHigher);
        shiftRow->addStretch(1);
        center->addLayout(shiftRow);
    }
    center->addStretch(1);
    bar->addLayout(center, 1);
    auto* right = new QVBoxLayout;
    {
        auto* playRow = new QHBoxLayout;
        m_playingStyles = buildPlayingStyleButtons(this, playRow);
        m_play = new QPushButton(tr("Play"), this);
        m_play->setObjectName(QStringLiteral("chordPlay"));
        m_play->setToolTip(tr("Play the voicing: all notes at once"));
        playRow->addWidget(m_play);
        m_favorite = new QToolButton(this);
        m_favorite->setObjectName(QStringLiteral("chordFavorite"));
        m_favorite->setCheckable(true);
        m_favorite->setText(QString::fromUtf8("★"));
        m_favorite->setToolTip(tr("Favorite this position (shown under Favorites)"));
        playRow->addSpacing(8);
        playRow->addWidget(m_favorite);
        m_use = new QPushButton(tr("Use"), this);
        m_use->setObjectName(QStringLiteral("chordUse"));
        m_use->setDefault(true);
        playRow->addWidget(m_use);
        right->addLayout(playRow);
    }
    {
        // H (stage 26e-3): the user's own chord diagrams
        auto* own = new QHBoxLayout;
        m_new = new QPushButton(tr("New..."), this);
        m_new->setObjectName(QStringLiteral("chordNew"));
        m_new->setToolTip(tr("Draw your own chord shape for this tuning"));
        m_edit = new QPushButton(tr("Edit..."), this);
        m_edit->setObjectName(QStringLiteral("chordEdit"));
        m_duplicate = new QPushButton(tr("Duplicate"), this);
        m_duplicate->setObjectName(QStringLiteral("chordDuplicate"));
        m_duplicate->setToolTip(tr("Copy this position (as moved) into your chords"));
        m_delete = new QPushButton(tr("Delete"), this);
        m_delete->setObjectName(QStringLiteral("chordDelete"));
        for (QPushButton* button : {m_new, m_edit, m_duplicate, m_delete}) own->addWidget(button);
        right->addLayout(own);
        connect(m_new, &QPushButton::clicked, this, [this] { (void)fresh(); });
        connect(m_edit, &QPushButton::clicked, this, [this] { (void)edit(); });
        connect(m_duplicate, &QPushButton::clicked, this, [this] { (void)duplicate(); });
        connect(m_delete, &QPushButton::clicked, this, [this] { (void)deleteSelected(); });
    }
    right->addStretch(1);
    bar->addLayout(right);
    outer->addLayout(bar);
    auto* hint = new QLabel(tr("Click: listen · double-click or Use: insert at the insert marker · "
                                  "drag a shape onto the tab lines or the piano roll"),
                               this);
    hint->setObjectName(QStringLiteral("chordHint"));
    hint->setEnabled(false);
    hint->setWordWrap(true);
    outer->addWidget(hint);

    {
        QSettings settings;
        m_favorites = settings.value(QLatin1String(kFavorites)).toStringList();
        m_mostRecent = settings.value(QLatin1String(kMostRecent)).toStringList();
        if (rememberPlayingStyle())
            m_playingStyle = static_cast<ChordPlayingStyle>(
                std::clamp(settings.value(QLatin1String(kPlayingStyle), 0).toInt(), 0, static_cast<int>(ChordPlayingStyle::Together)));
        const QByteArray geometry = settings.value(QLatin1String(kGeometry)).toByteArray();
        if (geometry.isEmpty() || !restoreGeometry(geometry)) resize(680, 620);
    }
    if (QAbstractButton* button = m_playingStyles->button(static_cast<int>(m_playingStyle))) button->setChecked(true);

    connect(m_search, &QLineEdit::textChanged, this, [this] { showGallery(); });
    connect(m_kind, &QComboBox::activated, this, [this] { showGallery(); });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this] { showGallery(); });
    connect(m_gallery, &ChordGallery::clicked, this, [this](const QString& ref) {
        // a different image: select, the shift starts at 0; the same one keeps it
        if (ref != selected()) (void)select(ref);
        (void)audition();
    });
    connect(m_gallery, &ChordGallery::activated, this, [this](const QString&) { (void)useSelected(); });
    connect(m_gallery, &ChordGallery::dragRequested, this, [this](const QString& ref) { startDrag(ref); });
    connect(m_lower, &QPushButton::clicked, this, [this] { (void)shiftFrets(-1); });
    connect(m_higher, &QPushButton::clicked, this, [this] { (void)shiftFrets(1); });
    connect(m_octaveLower, &QPushButton::clicked, this, [this] { (void)shiftOctave(-1); });
    connect(m_octaveHigher, &QPushButton::clicked, this, [this] { (void)shiftOctave(1); });
    connect(m_play, &QPushButton::clicked, this, [this] { (void)audition(); });
    connect(m_playingStyles, &QButtonGroup::idClicked, this,
            [this](int id) { setPlayingStyle(static_cast<ChordPlayingStyle>(id), true); });
    connect(m_favorite, &QToolButton::clicked, this, [this](bool on) { setFavorite(on); });
    connect(m_use, &QPushButton::clicked, this, [this] { (void)useSelected(); });

    setTarget(QString(), QString(), StringSet{}, Strum{}, 4);
}

void ChordWindow::setTarget(const QString& pattern, const QString& instrumentTitle, const StringSet& strings,
                              const Strum& strum, int stepsPerBeat, int octaveStart)
{
    // since 34k-8f also when the limit of the frets above the capo changes (an instrument of the core)
    const bool otherTuning = strings.openNote != m_strings.openNote || octaveStart != m_octaveStart || highestFret(strings) != highestFret(m_strings);
    m_octaveStart = octaveStart;
    m_gallery->setOctaveStart(octaveStart);
    m_pattern = pattern;
    m_strings = strings;
    m_strum = strum;
    m_perBeat = std::max(1, stepsPerBeat);
    QStringList tones;
    for (const int tone : strings.openNote) tones << toneName(tone);
    m_targetRow->setText(pattern.isEmpty()                 ? tr("Open an instrument pattern to use a chord")
                         : !strings.isStringInstrument() ? tr("For: %1 · %2 — voicings (no strings)").arg(instrumentTitle, pattern)
                                                         : tr("For: %1 · %2 — %3, capo %4")
                                                               .arg(instrumentTitle, pattern, tones.join(QLatin1Char(' ')))
                                                               .arg(strings.capo));
    if (QLabel* hint = findChild<QLabel*>(QStringLiteral("chordHint")))
        hint->setText(showsVoicings() ? tr("Click: listen · double-click or Use: insert at the insert marker, lowest note as "
                                           "shown · drag onto the piano roll: the lowest note lands on the row you drop it on")
                                        : tr("Click: listen · double-click or Use: insert at the insert marker · "
                                           "drag a shape onto the tab lines or the piano roll"));
    if (otherTuning) reread();
    showDetail();
}

void ChordWindow::reread()
{
    {
        QSettings settings;
        m_favorites = settings.value(QLatin1String(kFavorites)).toStringList();
        m_mostRecent = settings.value(QLatin1String(kMostRecent)).toStringList();
    }
    m_all = bundledChords(m_strings);  // only the collections of this tuning (AK1 a)
    for (Chord& own : fittingChords(ownChords(), m_strings)) m_all.push_back(std::move(own));
    {
        // the types that exist for this tuning — the selection stays if it still exists
        const QString previous = m_kind->currentData().toString();
        std::vector<QString> kinds;
        for (const Chord& a : m_all)
            if (std::find(kinds.begin(), kinds.end(), a.kind) == kinds.end()) kinds.push_back(a.kind);
        std::sort(kinds.begin(), kinds.end(), kindBefore);
        const QSignalBlocker signalBlocker(m_kind);
        m_kind->clear();
        m_kind->addItem(tr("All types"), QString());
        for (const QString& kind : kinds) m_kind->addItem(kind, kind);
        m_kind->setCurrentIndex(std::max(0, m_kind->findData(previous)));
    }
    buildTree();
}

void ChordWindow::showInFront()
{
    reread();
    show();
    raise();
    activateWindow();
    m_search->setFocus();
}

const Chord* ChordWindow::findChord(const QString& ref) const
{
    if (ref.isEmpty()) return nullptr;
    const auto matches = std::find_if(m_all.begin(), m_all.end(), [&](const Chord& a) { return a.name == ref; });
    return matches == m_all.end() ? nullptr : &*matches;
}

bool ChordWindow::fits(const Chord& chord) const
{
    const QString kind = m_kind->currentData().toString();
    if (!kind.isEmpty() && chord.kind != kind) return false;
    const QString haystack = QStringList{chord.title, chord.kind, chord.description, chord.name, placementText(chord), trTable(placementText(chord))}.join(QLatin1Char(' '));
    const QStringList words = m_search->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [&haystack](const QString& word) { return haystack.contains(word, Qt::CaseInsensitive); });
}

std::vector<ChordGallery::Group> ChordWindow::groupsOf(const QString& folder) const
{
    std::vector<ChordGallery::Group> groups;
    const auto flat = [&](const QString& title, const QStringList& refs) {
        ChordGallery::Group g{title, {}};
        for (const QString& n : refs)
            if (const Chord* a = findChord(n); a != nullptr && fits(*a)) g.chords.push_back(*a);
        if (!g.chords.empty()) groups.push_back(std::move(g));
    };
    // with a search across all, whichever folder is selected
    const bool search = !m_search->text().trimmed().isEmpty();
    if (!search && (folder == kFolderFavorites || folder == kFolderMostRecent))
    {
        flat(folder == kFolderFavorites ? tr("Favorites") : tr("Recently used"),
              folder == kFolderFavorites ? m_favorites : m_mostRecent);
        return groups;
    }

    // otherwise by root note and type, in the order of the types
    const QStringList parts = folder.split(QLatin1Char(':'));
    const int rootNote = parts.size() >= 2 ? parts[1].toInt() : -1;
    const QString kindOnly = parts.size() >= 3 ? parts.mid(2).join(QLatin1Char(':')) : QString();
    std::vector<const Chord*> choice;
    for (const Chord& a : m_all)
    {
        const bool own = ownChord(a.name);
        if (!search)
        {
            if (folder == kFolderOwn ? !own : (own || a.rootNote != rootNote)) continue;
            if (!kindOnly.isEmpty() && a.kind != kindOnly) continue;
        }
        if (fits(a)) choice.push_back(&a);
    }
    std::stable_sort(choice.begin(), choice.end(), [](const Chord* a, const Chord* b) {
        if (a->rootNote != b->rootNote) return a->rootNote < b->rootNote;
        if (a->kind != b->kind) return kindBefore(a->kind, b->kind);
        return rankOfPlacement(*a) < rankOfPlacement(*b);
    });
    for (const Chord* a : choice)
    {
        const QString header = headerOf(*a);
        if (groups.empty() || groups.back().chords.front().rootNote != a->rootNote || groups.back().chords.front().kind != a->kind)
            groups.push_back({header, {}});
        groups.back().chords.push_back(*a);
    }
    for (ChordGallery::Group& g : groups) g.title = QStringLiteral("%1 · %2").arg(g.title).arg(g.chords.size());
    return groups;
}

void ChordWindow::buildTree()
{
    const QString previous = folder();
    const QSignalBlocker signalBlocker(m_tree);
    m_tree->clear();
    const auto entry = [](QTreeWidgetItem* entry, const QString& text, const QString& folder) {
        entry->setText(0, text);
        entry->setData(0, kFolderRole, folder);
        return entry;
    };
    const auto countIn = [this](const QStringList& refs) {
        return static_cast<int>(std::count_if(refs.begin(), refs.end(), [this](const QString& n) { return findChord(n) != nullptr; }));
    };
    entry(new QTreeWidgetItem(m_tree), QString::fromUtf8("★ ") + tr("Favorites (%1)").arg(countIn(m_favorites)),
            kFolderFavorites);
    entry(new QTreeWidgetItem(m_tree), tr("Recently used (%1)").arg(countIn(m_mostRecent)), kFolderMostRecent);
    for (int rootNote = 0; rootNote < 12; ++rootNote)
    {
        std::vector<QString> kinds;
        int number = 0;
        for (const Chord& a : m_all)
            if (a.rootNote == rootNote && !ownChord(a.name))
            {
                ++number;
                if (std::find(kinds.begin(), kinds.end(), a.kind) == kinds.end()) kinds.push_back(a.kind);
            }
        if (number == 0) continue;
        std::sort(kinds.begin(), kinds.end(), kindBefore);
        QTreeWidgetItem* root =
            entry(new QTreeWidgetItem(m_tree), QStringLiteral("%1 (%2)").arg(rootNoteNames().at(rootNote)).arg(number),
                    rootNoteFolder(rootNote));
        for (const QString& kind : kinds)
        {
            const int here = static_cast<int>(std::count_if(m_all.begin(), m_all.end(), [&](const Chord& a) {
                return a.rootNote == rootNote && a.kind == kind && !ownChord(a.name);
            }));
            entry(new QTreeWidgetItem(root), QStringLiteral("%1 (%2)").arg(kind).arg(here), kindFolder(rootNote, kind));
        }
    }
    const int own = static_cast<int>(std::count_if(m_all.begin(), m_all.end(), [](const Chord& a) { return ownChord(a.name); }));
    entry(new QTreeWidgetItem(m_tree), tr("Your chords (%1)").arg(own), kFolderOwn);
    // the previous folder, otherwise C
    if (!selectFolder(previous) && !selectFolder(rootNoteFolder(0)) && m_tree->topLevelItemCount() > 0)
        m_tree->setCurrentItem(m_tree->topLevelItem(0));
    showGallery();
}

bool ChordWindow::selectFolder(const QString& folder)
{
    if (folder.isEmpty()) return false;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* top = m_tree->topLevelItem(i);
        if (top->data(0, kFolderRole).toString() == folder)
        {
            m_tree->setCurrentItem(top);
            return true;
        }
        for (int k = 0; k < top->childCount(); ++k)
            if (top->child(k)->data(0, kFolderRole).toString() == folder)
            {
                top->setExpanded(true);
                m_tree->setCurrentItem(top->child(k));
                return true;
            }
    }
    return false;
}

QString ChordWindow::folder() const
{
    const QTreeWidgetItem* current = m_tree->currentItem();
    return current == nullptr ? QString() : current->data(0, kFolderRole).toString();
}

void ChordWindow::showGallery()
{
    m_gallery->setGroups(groupsOf(folder()));
    m_gallery->setSelected(selected());
}

void ChordWindow::setSearch(const QString& text)
{
    m_search->setText(text);  // shows through textChanged
}

void ChordWindow::setKind(const QString& kind)
{
    m_kind->setCurrentIndex(std::max(0, m_kind->findData(kind)));
    showGallery();
}

bool ChordWindow::select(const QString& ref)
{
    if (findChord(ref) == nullptr) return false;
    m_gallery->setSelected(ref);
    m_shift = 0;
    if (const Chord* a = findChord(ref); a != nullptr && !a->isChordDiagram()) m_lowest = defaultLowest(*a, m_octaveStart);
    const QRect cell = m_gallery->cell(ref);
    if (!cell.isEmpty()) m_scrollArea->ensureVisible(cell.center().x(), cell.center().y(), 0, cell.height());
    showDetail();
    return true;
}

QString ChordWindow::selected() const
{
    return findChord(m_gallery->selected()) != nullptr ? m_gallery->selected() : QString();
}

std::optional<Chord> ChordWindow::placement() const
{
    const Chord* a = findChord(selected());
    if (a == nullptr) return std::nullopt;
    if (!a->isChordDiagram()) return *a;
    return shiftedChordDiagram(*a, m_shift);
}

bool ChordWindow::shiftFrets(int frets)
{
    const Chord* a = findChord(selected());
    if (a == nullptr || frets == 0) return false;
    const int fresh = m_shift + frets;
    if (!tonesOfChordDiagram(*a, m_strings, fresh)) return false;
    m_shift = fresh;
    showDetail();
    return true;
}

bool ChordWindow::shiftOctave(int octaves)
{
    const Chord* a = findChord(selected());
    if (a == nullptr || a->isChordDiagram() || octaves == 0) return false;
    const int fresh = m_lowest + 12 * octaves;
    if (!tonesOfVoicing(*a, fresh)) return false;
    m_lowest = fresh;
    showDetail();
    return true;
}

void ChordWindow::setPlayingStyle(ChordPlayingStyle kind, bool withAudition)
{
    m_playingStyle = kind;
    if (QAbstractButton* button = m_playingStyles->button(static_cast<int>(kind)); button != nullptr && !button->isChecked())
        button->setChecked(true);
    if (rememberPlayingStyle()) QSettings().setValue(QLatin1String(kPlayingStyle), static_cast<int>(kind));
    if (withAudition) (void)audition();
}

bool ChordWindow::audition()
{
    const std::optional<Chord> l = placement();
    if (!l) return false;
    const Pattern notes = chordForListening(*l, m_strings, m_strum, m_playingStyle, m_perBeat, m_lowest);
    if (notes.notes.empty()) return false;
    Q_EMIT previewRequested(notes);
    return true;
}

bool ChordWindow::useSelected()
{
    const std::optional<Chord> l = placement();
    if (!l || m_pattern.isEmpty()) return false;
    if (l->isChordDiagram() ? !tonesOfChordDiagram(*l, m_strings) : !tonesOfVoicing(*l, m_lowest)) return false;
    const QString ref = selected();
    Q_EMIT useRequested(*l, reference());
    rememberUsed(ref);
    return true;
}

void ChordWindow::rememberUsed(const QString& ref)
{
    if (findChord(ref) == nullptr) return;
    m_mostRecent.removeAll(ref);
    m_mostRecent.prepend(ref);
    while (m_mostRecent.size() > kMostRecentMax) m_mostRecent.removeLast();
    remember();
    buildTree();
}

bool ChordWindow::isFavorite(const QString& ref) const
{
    return m_favorites.contains(ref);
}

void ChordWindow::setFavorite(bool on)
{
    const QString ref = selected();
    if (ref.isEmpty() || on == isFavorite(ref)) return;
    if (on)
        m_favorites.append(ref);
    else
        m_favorites.removeAll(ref);
    remember();
    buildTree();
}

void ChordWindow::remember() const
{
    QSettings settings;
    settings.setValue(QLatin1String(kFavorites), m_favorites);
    settings.setValue(QLatin1String(kMostRecent), m_mostRecent);
}

void ChordWindow::startDrag(const QString& ref)
{
    if (findChord(ref) == nullptr) return;
    if (ref != selected()) (void)select(ref);
    auto* data = new QMimeData;
    data->setData(QLatin1String(kMimeType),
                   QStringLiteral("%1\n%2").arg(ref).arg(showsVoicings() ? m_lowest : m_shift).toUtf8());
    auto* tension = new QDrag(m_gallery);
    tension->setMimeData(data);
    if (const std::optional<Chord> l = placement())
    {
        QPixmap image(ChordGallery::kImageWidth, ChordGallery::kImageHeight);
        image.fill(palette().color(QPalette::Base));
        QPainter p(&image);
        drawChordImage(p, QRectF(image.rect()), *l, m_lowest, ChordDiagramSize::Small, palette());
        p.end();
        tension->setPixmap(image);
        tension->setHotSpot(QPoint(image.width() / 2, image.height() / 2));
    }
    if (tension->exec(Qt::CopyAction) == Qt::CopyAction) rememberUsed(ref);
}

void ChordWindow::showDetail()
{
    if (m_use == nullptr) return;  // during construction
    const Chord* a = findChord(selected());
    const std::optional<Chord> l = placement();
    m_field->setChord(l ? *l : Chord{}, m_lowest);
    // chord diagram or voicing (S-T14 a F, G): what belongs to the kind is shown
    const bool voicing = showsVoicings();
    m_lower->setVisible(!voicing);
    m_higher->setVisible(!voicing);
    m_octaveLower->setVisible(voicing);
    m_octaveHigher->setVisible(voicing);
    m_play->setVisible(voicing);
    for (QAbstractButton* button : m_playingStyles->buttons()) button->setVisible(!voicing);
    m_shiftText->setText(voicing && l ? tr("Lowest note %1").arg(toneName(m_lowest)) : tr("Move"));
    m_unusual->setText(unusualText());
    m_unusual->setVisible(!m_unusual->text().isEmpty());
    m_computed->setVisible(a != nullptr && a->origin == QLatin1String(kOriginComputed));
    if (a == nullptr || !l)
    {
        m_title->setText(tr("<i>Select a chord</i>"));
        m_tones->clear();
    }
    else
    {
        const QString placement = m_shift == 0 ? a->description
                                                 : tr("%1, moved %2 fret(s) — %3")
                                                       .arg(a->description)
                                                       .arg(m_shift > 0 ? QStringLiteral("+%1").arg(m_shift)
                                                                               : QString::number(m_shift))
                                                       .arg(trTable(placementText(*l)));
        m_title->setText(QStringLiteral("<b>%1</b> · %2").arg(gallerySymbol(*a).toHtmlEscaped(), placement.toHtmlEscaped()));
        m_tones->setText(detailText());
    }
    const bool present = l.has_value();
    m_lower->setEnabled(present && a != nullptr && tonesOfChordDiagram(*a, m_strings, m_shift - 1).has_value());
    m_higher->setEnabled(present && a != nullptr && tonesOfChordDiagram(*a, m_strings, m_shift + 1).has_value());
    m_octaveLower->setEnabled(present && a != nullptr && tonesOfVoicing(*a, m_lowest - 12).has_value());
    m_octaveHigher->setEnabled(present && a != nullptr && tonesOfVoicing(*a, m_lowest + 12).has_value());
    m_play->setEnabled(present);
    for (QAbstractButton* button : m_playingStyles->buttons()) button->setEnabled(present);
    m_favorite->setEnabled(present);
    {
        const QSignalBlocker signalBlocker(m_favorite);
        m_favorite->setChecked(present && isFavorite(selected()));
    }
    m_use->setEnabled(present && !m_pattern.isEmpty());
    // H: Edit and Duplicate on every position, Delete only on a user chord
    m_new->setEnabled(!m_pattern.isEmpty() || m_strings.isStringInstrument());
    m_edit->setEnabled(present);
    m_edit->setToolTip(a != nullptr && ownChord(a->name) ? tr("Edit your chord")
                                                                     : tr("Edit a copy of this position in your chords"));
    m_duplicate->setEnabled(present);
    m_delete->setEnabled(present && a != nullptr && ownChord(a->name));
    m_delete->setToolTip(m_delete->isEnabled() ? tr("Delete your chord") : tr("Only your own chords can be deleted"));
    m_use->setToolTip(m_pattern.isEmpty() ? tr("Open an instrument pattern first")
                                         : tr("Insert at the insert marker of %1 (Shift+click in the bar row moves it)").arg(m_pattern));
}

QString ChordWindow::detailText() const
{
    const std::optional<Chord> l = placement();
    if (!l) return {};
    QStringList names;
    const auto tones = l->isChordDiagram() ? tonesOfChordDiagram(*l, m_strings) : tonesOfVoicing(*l, m_lowest);
    if (tones)
        for (const ChordTone& t : *tones) names << toneName(t.pitch);
    return tr("Notes: %1").arg(names.join(QLatin1Char(' ')));
}

QString ChordWindow::unusualText() const
{
    const Chord* a = findChord(selected());
    if (a == nullptr) return {};
    const std::optional<std::vector<int>> foreign = foreignPitchClasses(*a);
    if (!foreign || foreign->empty()) return {};
    return tr("unusual: %1 not in %2").arg(toneList(*foreign), a->title);
}

QStringList ChordWindow::galleryRows() const
{
    QStringList rows;
    for (const ChordGallery::Group& g : m_gallery->groups())
    {
        rows << QStringLiteral("[%1]").arg(g.title);
        for (const Chord& a : g.chords) rows << a.name;
    }
    return rows;
}

QStringList ChordWindow::treeRows() const
{
    QStringList rows;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem* top = m_tree->topLevelItem(i);
        rows << top->text(0);
        for (int k = 0; k < top->childCount(); ++k) rows << QStringLiteral("  ") + top->child(k)->text(0);
    }
    return rows;
}

bool ChordWindow::openDialog(const Chord& chordTemplate)
{
    ChordDialog dialog(chordTemplate, m_strings, m_strum, m_perBeat, m_playingStyle, this, m_lowest);
    connect(&dialog, &ChordDialog::previewRequested, this, &ChordWindow::previewRequested);
    connect(&dialog, &ChordDialog::playingStyleSelected, this, [this](ChordPlayingStyle kind) { setPlayingStyle(kind); });
    if (lumi::ui::executeDialog(dialog) != QDialog::Accepted || dialog.saved().isEmpty()) return false;
    showOwn(dialog.saved());
    return true;
}

void ChordWindow::showOwn(const QString& ref)
{
    reread();
    (void)selectFolder(kFolderOwn);
    (void)select(ref);
}

bool ChordWindow::fresh()
{
    Chord empty;
    empty.kind = QStringLiteral("major");
    if (showsVoicings())
    {
        m_lowest = m_octaveStart;  // an empty voicing: the keyboard from its octave up
        return openDialog(empty);
    }
    empty.emptyStrings = m_strings.openNote;
    empty.frets.assign(m_strings.openNote.size(), -1);  // no string plays yet
    empty.finger.assign(m_strings.openNote.size(), 0);
    return openDialog(empty);
}

bool ChordWindow::edit()
{
    const Chord* a = findChord(selected());
    std::optional<Chord> l = placement();
    if (a == nullptr || !l) return false;
    if (!ownChord(a->name)) l->name.clear();  // a preset: a copy of the user's own
    return openDialog(*l);
}

bool ChordWindow::duplicate()
{
    std::optional<Chord> l = placement();
    if (!l) return false;
    l->origin.clear();
    const QString name = freeChordName(l->title);
    const QString file = ownChordFile(name);
    if (file.isEmpty() || !saveChord(file, *l)) return false;
    showOwn(QLatin1String(kOwnPrefix) + name);
    return true;
}

bool ChordWindow::deleteSelected()
{
    const QString ref = selected();
    const Chord* a = findChord(ref);
    if (a == nullptr || !ownChord(ref)) return false;
    QMessageBox prompt(QMessageBox::Question, tr("Chords"), tr("Delete your chord %1?").arg(a->title),
                      QMessageBox::Yes | QMessageBox::No, this);
    prompt.setObjectName(QStringLiteral("chordDeleteQuestion"));
    if (lumi::ui::executeDialog(prompt) != QMessageBox::Yes) return false;
    if (!deleteOwnChord(ref)) return false;
    m_favorites.removeAll(ref);
    m_mostRecent.removeAll(ref);
    remember();
    reread();
    showDetail();
    return true;
}

void ChordWindow::undo()
{
    Q_EMIT undoRequested(false);
}

void ChordWindow::redo()
{
    Q_EMIT undoRequested(true);
}

void ChordWindow::hideEvent(QHideEvent* event)
{
    QSettings().setValue(QLatin1String(kGeometry), saveGeometry());
    QWidget::hideEvent(event);
}

}  // namespace lumi::loop
