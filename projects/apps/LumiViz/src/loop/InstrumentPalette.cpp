/**
 * @file InstrumentPalette.cpp
 * @brief Loop: the "Instruments" window (Loop_Konzept.md §4h, stage 14c)
 */

#include "loop/InstrumentPalette.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/Deluxe.hpp"
#include "loop/Level.hpp"
#include <QColor>
#include <cmath>

#include "loop/Loop.hpp"
#include "core/Language.hpp"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

const char* const kFavorites = "instrumentPalette/favorites";
const char* const kMostRecent = "instrumentPalette/recent";
const char* const kGeometry = "instrumentPalette/geometry";

constexpr int kRoleSoundRef = Qt::UserRole + 1;  ///< on a leaf: what a pattern calls the instrument
constexpr int kRoleHeader = Qt::UserRole + 2;     ///< on a header: its name without the number

const QString kHeaderFavorites = QStringLiteral("Favorites");
const QString kHeaderRecent = QStringLiteral("Recently used");
const QString kHeaderOwn = QStringLiteral("My files");

constexpr int kPitchBass = 36;    // C2
constexpr int kPitchOther = 60;   // C4

constexpr int kMeasurementTickMs = 100;    // how often the window checks whether the measurement is done

}  // namespace

int InstrumentPalette::pitchForKind(const QString& kind)
{
    // a bass and a beat for a drum track (K3 a) play low
    const QString key = validKind(kind);
    return key == QLatin1String("bass") || key == QLatin1String("drums") ? kPitchBass : kPitchOther;
}

InstrumentPalette::InstrumentPalette(QWidget* parent) : QWidget(parent, Qt::Window)
{
    setObjectName(QStringLiteral("instrumentPalette"));
    setWindowTitle(tr("Instruments"));

    // Ctrl+Z / Ctrl+Y (Z1 a, S115): the window is one of its own — the shortcut of
    // Edit → Undo in the main window does not apply here, and after Use this window
    // is the active one. In the search the input field takes the keys itself.
    auto* back = new QShortcut(QKeySequence::Undo, this);
    back->setObjectName(QStringLiteral("instrumentPaletteUndo"));
    connect(back, &QShortcut::activated, this, &InstrumentPalette::undo);
    auto* before = new QShortcut(QKeySequence::Redo, this);
    before->setObjectName(QStringLiteral("instrumentPaletteRedo"));
    connect(before, &QShortcut::activated, this, &InstrumentPalette::redo);

    auto* outer = new QVBoxLayout(this);

    // --- at the top: search and browse by genre
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("instrumentPaletteSearch"));
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->setToolTip(tr("Searches name, type, genres, description and the mark Deluxe"));
    m_search->installEventFilter(this);
    m_genre = new QComboBox(this);
    m_genre->setObjectName(QStringLiteral("instrumentPaletteGenre"));
    m_genre->setMinimumWidth(130);
    m_genre->setToolTip(tr("Show only instruments that carry this genre"));
    auto* header = new QHBoxLayout;
    header->addWidget(m_search, 1);
    header->addWidget(new QLabel(tr("Genre"), this));
    header->addWidget(m_genre);
    outer->addLayout(header);

    m_targetRow = new QLabel(this);
    m_targetRow->setObjectName(QStringLiteral("instrumentPaletteTarget"));
    m_targetRow->setEnabled(false);  // gray: information
    outer->addWidget(m_targetRow);

    // --- the tree
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("instrumentPaletteTree"));
    m_tree->setHeaderHidden(true);
    // the second column (27f): how far an own instrument deviates from the others
    m_tree->setColumnCount(2);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setUniformRowHeights(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    outer->addWidget(m_tree, 1);

    // --- at the bottom: what is selected
    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("instrumentPaletteTitle"));
    m_title->setTextFormat(Qt::RichText);
    m_sentence = new QLabel(this);
    m_sentence->setObjectName(QStringLiteral("instrumentPaletteDescription"));
    m_sentence->setWordWrap(true);
    m_sentence->setEnabled(false);
    m_sentence->setMinimumHeight(m_sentence->fontMetrics().lineSpacing() * 2);
    m_sentence->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    outer->addWidget(m_title);
    outer->addWidget(m_sentence);

    m_pitch = new QComboBox(this);
    m_pitch->setObjectName(QStringLiteral("instrumentPalettePreviewNote"));
    m_pitch->setToolTip(tr("The note a click plays; it follows the type (a bass plays low)"));
    for (int height = 24; height <= 84; height += 12) m_pitch->addItem(toneName(height), height);  // C1 … C6
    m_play = new QPushButton(tr("Play"), this);
    m_play->setObjectName(QStringLiteral("instrumentPalettePlay"));
    m_favorite = new QToolButton(this);
    m_favorite->setObjectName(QStringLiteral("instrumentPaletteFavorite"));
    m_favorite->setCheckable(true);
    m_favorite->setText(QString::fromUtf8("★"));  // as in the Effect Palette
    m_favorite->setToolTip(tr("Favorite (shown at the top)"));
    m_use = new QPushButton(tr("Use"), this);
    m_use->setObjectName(QStringLiteral("instrumentPaletteUse"));
    m_use->setDefault(true);
    auto* foot = new QHBoxLayout;
    foot->addWidget(new QLabel(tr("Preview note"), this));
    foot->addWidget(m_pitch);
    foot->addWidget(m_play);
    foot->addWidget(m_favorite);
    foot->addStretch(1);
    foot->addWidget(m_use);
    outer->addLayout(foot);
    auto* hint = new QLabel(tr("Click plays the instrument · double-click uses it in the pattern"), this);
    hint->setEnabled(false);
    outer->addWidget(hint);

    {
        QSettings settings;
        m_favorites = settings.value(QLatin1String(kFavorites)).toStringList();
        m_mostRecent = settings.value(QLatin1String(kMostRecent)).toStringList();
        const QByteArray geometry = settings.value(QLatin1String(kGeometry)).toByteArray();
        if (geometry.isEmpty() || !restoreGeometry(geometry)) resize(440, 620);
    }

    connect(m_search, &QLineEdit::textChanged, this, [this] { applyFilter(); });
    connect(m_genre, &QComboBox::activated, this, [this] { applyFilter(); });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* fresh, QTreeWidgetItem*) {
        // another instrument: the pitch of its kind
        if (fresh != nullptr)
            if (const Instrument* instrument = findInstrument(fresh->data(0, kRoleSoundRef).toString()))
                setPreviewPitch(pitchForKind(instrument->kind));
        showDetail();
    });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* entry) {
        if (entry != nullptr && !entry->data(0, kRoleSoundRef).toString().isEmpty()) (void)audition();
    });
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* entry) {
        if (entry != nullptr && !entry->data(0, kRoleSoundRef).toString().isEmpty()) (void)useSelected();
    });
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& place) { showMenu(place); });
    connect(m_play, &QPushButton::clicked, this, [this] { (void)audition(); });
    connect(m_use, &QPushButton::clicked, this, [this] { (void)useSelected(); });
    connect(m_favorite, &QToolButton::clicked, this, [this](bool on) { setFavorite(on); });

    m_measurementTimer = new QTimer(this);
    m_measurementTimer->setInterval(kMeasurementTickMs);
    connect(m_measurementTimer, &QTimer::timeout, this, [this] {
        if (m_measurement != nullptr && m_measurement->done.load()) applyMeasurement();
    });

    // read only: measuring happens when the window is shown or read again (IP1 a) —
    // whoever builds it calls `showInFront` or `reread` right afterwards
    read(false);
    setTarget(QString());
}

InstrumentPalette::~InstrumentPalette()
{
    finishMeasurement();
}

// --- the tree ----------------------------------------------------------------

const Instrument* InstrumentPalette::findInstrument(const QString& soundRef) const
{
    if (soundRef.isEmpty()) return nullptr;
    const auto matches = std::find_if(m_all.begin(), m_all.end(),
                                      [&soundRef](const Instrument& i) { return i.name == soundRef; });
    return matches == m_all.end() ? nullptr : &*matches;
}

QTreeWidgetItem* InstrumentPalette::leaf(QTreeWidgetItem* header, const Instrument& instrument)
{
    auto* entry = new QTreeWidgetItem(header);
    entry->setText(0, shownTitle(instrument));
    entry->setData(0, kRoleSoundRef, instrument.name);
    entry->setToolTip(0, shownDescription(instrument));
    showDistance(entry, instrument.name);
    return entry;
}

void InstrumentPalette::showDistance(QTreeWidgetItem* entry, const QString& soundRef)
{
    // the *Deluxe* mark (UF16 a), followed by the deviation from the reference (27f)
    QStringList texts;
    QStringList hints;
    if (const Instrument* instrument = findInstrument(soundRef))
        if (const DeluxeMethod* method = deluxeOf(*instrument))
        {
            texts << deluxeTitle();
            hints << deluxeHint(*method);
        }
    const auto distance = distanceOf(soundRef);
    if (distance)
    {
        texts << QStringLiteral("%1%2 dB").arg(*distance > 0.0 ? QStringLiteral("+") : QStringLiteral("−"))
                     .arg(std::abs(*distance), 0, 'f', 1);
        hints << (*distance > 0.0 ? tr("Louder than the other instruments — open it and use Match")
                                    : tr("Quieter than the other instruments — open it and use Match"));
    }
    entry->setText(1, texts.join(QStringLiteral(" · ")));
    entry->setToolTip(1, hints.join(QStringLiteral("\n")));
    if (distance)
        entry->setForeground(1, QColor(0xd9, 0xa4, 0x3a));
    else  // information, not a warning: like the gray rows of the window
        entry->setForeground(1, m_tree->palette().brush(QPalette::PlaceholderText));
}

void InstrumentPalette::showDistances()
{
    // only the column: the tree stays as it is (selection, scrolling, filter)
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* header = m_tree->topLevelItem(i);
        for (int k = 0; k < header->childCount(); ++k)
        {
            QTreeWidgetItem* entry = header->child(k);
            const QString soundRef = entry->data(0, kRoleSoundRef).toString();
            if (!soundRef.isEmpty()) showDistance(entry, soundRef);
        }
    }
}

void InstrumentPalette::rememberDistance(const QString& soundRef, const std::optional<double>& distance)
{
    if (distance && std::abs(*distance) > kReferenceToleranceDb)
        m_distances[soundRef] = *distance;
    else
        m_distances.erase(soundRef);
}

// --- the measurement of the deviations (IP1 a) -------------------------------------

void InstrumentPalette::startMeasurement(std::vector<Instrument> open)
{
    m_measurement = std::make_unique<Measurement>();
    Measurement* measurement = m_measurement.get();
    measurement->thread = std::thread([measurement, open = std::move(open)] {
        for (const Instrument& instrument : open)
        {
            if (measurement->cancel.load()) break;
            measurement->result.emplace_back(instrument.name, rememberedDistanceToReference(instrument, kLevelRate));
        }
        measurement->done.store(true);
    });
    m_measurementTimer->start();
}

void InstrumentPalette::finishMeasurement()
{
    if (m_measurement == nullptr) return;
    m_measurement->cancel.store(true);
    if (m_measurement->thread.joinable()) m_measurement->thread.join();
    m_measurement.reset();  // what has already been measured is remembered
    m_measurementTimer->stop();
}

void InstrumentPalette::applyMeasurement()
{
    if (m_measurement == nullptr) return;
    if (m_measurement->thread.joinable()) m_measurement->thread.join();
    for (const auto& [soundRef, distance] : m_measurement->result) rememberDistance(soundRef, distance);
    m_measurement.reset();
    m_measurementTimer->stop();
    showDistances();
}

void InstrumentPalette::waitForDistances()
{
    applyMeasurement();
}

std::optional<double> InstrumentPalette::distanceOf(const QString& soundRef) const
{
    const auto present = m_distances.find(soundRef);
    return present == m_distances.end() ? std::nullopt : std::optional<double>(present->second);
}

void InstrumentPalette::reread()
{
    read(true);
}

void InstrumentPalette::read(bool measure)
{
    finishMeasurement();  // one that is running measures the old files
    {
        // Favourites and recent ones as they are remembered now: the window exists once per editor
        // (instrument editor, drum editor) — the other one may have changed them
        QSettings settings;
        m_favorites = settings.value(QLatin1String(kFavorites)).toStringList();
        m_mostRecent = settings.value(QLatin1String(kMostRecent)).toStringList();
    }
    m_all = instruments();
    for (Instrument& own : ownInstruments()) m_all.push_back(std::move(own));
    // 27f: how far the own ones are from the reference — the bundled ones are at it. Remembered values
    // at once, the rest on the thread (IP1 a): the UI computes nothing here
    m_distances.clear();
    std::vector<Instrument> open;
    for (const Instrument& instrument : m_all)
    {
        if (!isOwnInstrument(instrument.name) || !levelMeasurable(instrument)) continue;
        if (const auto remembered = rememberedDistance(instrument, kLevelRate))
            rememberDistance(instrument.name, *remembered);
        else if (measure)
            open.push_back(instrument);
    }
    {
        // the genres that exist — the selection stays if it still exists
        const QString selectedGenre = m_genre->currentData().toString();
        const QSignalBlocker rest(m_genre);
        m_genre->clear();
        m_genre->addItem(tr("All"), QString());
        for (const QString& genre : knownGenres()) m_genre->addItem(trTable(genre), genre);
        m_genre->setCurrentIndex(std::max(0, m_genre->findData(selectedGenre)));
    }
    buildTree();
    if (!open.empty()) startMeasurement(std::move(open));
}

void InstrumentPalette::buildTree()
{
    const QString previous = selected();
    // the headers that were folded stay folded
    QStringList folded;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        if (!m_tree->topLevelItem(i)->isExpanded()) folded << m_tree->topLevelItem(i)->data(0, kRoleHeader).toString();

    const QSignalBlocker rest(m_tree);
    m_tree->clear();
    const auto header = [this](const QString& name) {
        auto* entry = new QTreeWidgetItem(m_tree);
        entry->setData(0, kRoleHeader, name);
        entry->setFlags(Qt::ItemIsEnabled);
        QFont bold = entry->font(0);
        bold.setBold(true);
        entry->setFont(0, bold);
        return entry;
    };
    const auto list = [this, &header](const QString& name, const QStringList& soundRefs) {
        QTreeWidgetItem* entry = header(name);
        for (const QString& soundRef : soundRefs)
            if (const Instrument* instrument = findInstrument(soundRef)) leaf(entry, *instrument);
    };
    list(kHeaderFavorites, m_favorites);
    list(kHeaderRecent, m_mostRecent);
    for (const InstrumentKind& kind : instrumentKinds())
    {
        QTreeWidgetItem* entry = header(QLatin1String(kind.title));
        for (const Instrument& instrument : m_all)
            if (!isOwnInstrument(instrument.name) && validKind(instrument.kind) == QLatin1String(kind.key))
                leaf(entry, instrument);
    }
    QTreeWidgetItem* own = header(kHeaderOwn);
    for (const Instrument& instrument : m_all)
        if (isOwnInstrument(instrument.name)) leaf(own, instrument);
    if (own->childCount() == 0)
    {
        // nothing of the user's own yet: say how something gets here
        auto* empty = new QTreeWidgetItem(own);
        empty->setText(0, tr("Save an instrument in the creator to see it here"));
        empty->setFlags(Qt::NoItemFlags);
    }
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        m_tree->topLevelItem(i)->setExpanded(!folded.contains(m_tree->topLevelItem(i)->data(0, kRoleHeader).toString()));
    applyFilter();
    if (!previous.isEmpty()) (void)select(previous);
    showDetail();
}

bool InstrumentPalette::fits(const Instrument& instrument) const
{
    const QString genre = m_genre->currentData().toString();
    if (!genre.isEmpty() && !instrument.genres.contains(genre, Qt::CaseInsensitive)) return false;
    const QString haystack = QStringList{shownTitle(instrument), instrument.title, trTable(kindTitle(instrument.kind)),
                                    instrument.genres.join(QLatin1Char(' ')), trTable(instrument.genres).join(QLatin1Char(' ')),
                                    shownDescription(instrument),
                                    deluxeOf(instrument) != nullptr ? deluxeTitle() : QString()}
                            .join(QLatin1Char(' '));
    const QStringList words = m_search->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(),
                       [&haystack](const QString& word) { return haystack.contains(word, Qt::CaseInsensitive); });
}

void InstrumentPalette::applyFilter()
{
    const bool filtered = !m_search->text().trimmed().isEmpty() || !m_genre->currentData().toString().isEmpty();
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* header = m_tree->topLevelItem(i);
        int visible = 0;
        bool placeholder = false;
        for (int k = 0; k < header->childCount(); ++k)
        {
            QTreeWidgetItem* entry = header->child(k);
            const Instrument* instrument = findInstrument(entry->data(0, kRoleSoundRef).toString());
            if (instrument == nullptr)
            {
                placeholder = true;
                entry->setHidden(filtered);
                continue;
            }
            const bool showWindow = fits(*instrument);
            entry->setHidden(!showWindow);
            if (showWindow) ++visible;
        }
        // the favourites carry the star of the button, as in the Effect Palette
        const QString headerName = header->data(0, kRoleHeader).toString();
        const QString name = headerName == kHeaderFavorites ? QString::fromUtf8("★ ") + trTable(headerName) : trTable(headerName);
        header->setText(0, visible > 0 ? QStringLiteral("%1  (%2)").arg(name).arg(visible) : name);
        // a header without a match disappears — only "My files" stays without a filter and says how to fill it
        header->setHidden(visible == 0 && !(placeholder && !filtered));
    }
    // the selected one is filtered out: nothing is selected
    if (QTreeWidgetItem* current = m_tree->currentItem(); current != nullptr && current->isHidden())
        m_tree->setCurrentItem(nullptr);
    showDetail();
}

QStringList InstrumentPalette::rows() const
{
    QStringList rows;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem* header = m_tree->topLevelItem(i);
        if (header->isHidden()) continue;
        rows << QStringLiteral("[%1]").arg(header->data(0, kRoleHeader).toString());
        for (int k = 0; k < header->childCount(); ++k)
        {
            const QString soundRef = header->child(k)->data(0, kRoleSoundRef).toString();
            if (!header->child(k)->isHidden() && !soundRef.isEmpty()) rows << soundRef;
        }
    }
    return rows;
}

QStringList InstrumentPalette::below(const QString& headerName) const
{
    QStringList soundRefs;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem* header = m_tree->topLevelItem(i);
        if (header->isHidden() || header->data(0, kRoleHeader).toString() != headerName) continue;
        for (int k = 0; k < header->childCount(); ++k)
        {
            const QString soundRef = header->child(k)->data(0, kRoleSoundRef).toString();
            if (!header->child(k)->isHidden() && !soundRef.isEmpty()) soundRefs << soundRef;
        }
    }
    return soundRefs;
}

// --- what the controls trigger ----------------------------------------

void InstrumentPalette::setTarget(const QString& pattern, const QString& lane)
{
    m_target = pattern;
    m_targetRow->setText(pattern.isEmpty() ? tr("Open an instrument pattern to use an instrument")
                         : lane.isEmpty() ? tr("For pattern: %1").arg(pattern)
                                          : tr("For track: %1 (%2)").arg(lane, pattern));
    showDetail();
}

void InstrumentPalette::showInFront()
{
    reread();
    show();
    raise();
    activateWindow();
    m_search->setFocus();
    m_search->selectAll();
}

bool InstrumentPalette::showKind(const QString& kind)
{
    const QString title = kindTitle(kind);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* header = m_tree->topLevelItem(i);
        if (header->isHidden() || header->data(0, kRoleHeader).toString() != title) continue;
        header->setExpanded(true);
        m_tree->scrollToItem(header, QAbstractItemView::PositionAtTop);
        return true;
    }
    return false;
}

void InstrumentPalette::setSearch(const QString& text)
{
    m_search->setText(text);  // filters via textChanged
}

void InstrumentPalette::setGenre(const QString& genre)
{
    m_genre->setCurrentIndex(std::max(0, m_genre->findData(genre)));
    applyFilter();
}

bool InstrumentPalette::select(const QString& soundRef)
{
    if (soundRef.isEmpty()) return false;
    // rather the leaf under its kind or under "My files" than the one under Favorites
    QTreeWidgetItem* found = nullptr;
    for (int i = m_tree->topLevelItemCount() - 1; i >= 0 && found == nullptr; --i)
    {
        QTreeWidgetItem* header = m_tree->topLevelItem(i);
        if (header->isHidden()) continue;
        for (int k = 0; k < header->childCount(); ++k)
            if (!header->child(k)->isHidden() && header->child(k)->data(0, kRoleSoundRef).toString() == soundRef)
            {
                found = header->child(k);
                break;
            }
    }
    if (found == nullptr) return false;
    found->parent()->setExpanded(true);
    m_tree->setCurrentItem(found);
    m_tree->scrollToItem(found);
    return true;
}

QString InstrumentPalette::selected() const
{
    const QTreeWidgetItem* current = m_tree->currentItem();
    return current == nullptr ? QString() : current->data(0, kRoleSoundRef).toString();
}

int InstrumentPalette::previewPitch() const
{
    return m_pitch->currentData().toInt();
}

void InstrumentPalette::setPreviewPitch(int height)
{
    const int slot = m_pitch->findData(height);
    if (slot >= 0) m_pitch->setCurrentIndex(slot);
}

bool InstrumentPalette::audition()
{
    const QString soundRef = selected();
    if (soundRef.isEmpty()) return false;
    Q_EMIT toneRequested(soundRef, previewPitch());
    return true;
}

bool InstrumentPalette::useSelected()
{
    const QString soundRef = selected();
    if (soundRef.isEmpty() || m_target.isEmpty()) return false;
    Q_EMIT useRequested(soundRef);
    m_mostRecent.removeAll(soundRef);
    m_mostRecent.prepend(soundRef);
    while (m_mostRecent.size() > kMostRecentMax) m_mostRecent.removeLast();
    remember();
    buildTree();
    return true;
}

bool InstrumentPalette::isFavorite(const QString& soundRef) const
{
    return m_favorites.contains(soundRef);
}

void InstrumentPalette::setFavorite(bool on)
{
    const QString soundRef = selected();
    if (soundRef.isEmpty() || on == isFavorite(soundRef)) return;
    if (on)
        m_favorites.append(soundRef);
    else
        m_favorites.removeAll(soundRef);
    remember();
    buildTree();
}

bool InstrumentPalette::deleteSelected()
{
    const QString soundRef = selected();
    if (!isOwnInstrument(soundRef)) return false;
    if (!deleteOwn(soundRef.mid(static_cast<int>(qstrlen(kOwnPrefix))))) return false;
    m_favorites.removeAll(soundRef);
    m_mostRecent.removeAll(soundRef);
    remember();
    reread();
    return true;
}

void InstrumentPalette::remember() const
{
    QSettings settings;
    settings.setValue(QLatin1String(kFavorites), m_favorites);
    settings.setValue(QLatin1String(kMostRecent), m_mostRecent);
}

void InstrumentPalette::showDetail()
{
    if (m_use == nullptr) return;  // during construction
    const Instrument* instrument = findInstrument(selected());
    if (instrument == nullptr)
    {
        m_title->setText(tr("<i>Select an instrument</i>"));
        m_title->setToolTip(QString());
        m_sentence->clear();
    }
    else
    {
        QStringList parts{trTable(kindTitle(instrument->kind))};
        if (!instrument->genres.isEmpty()) parts << trTable(instrument->genres).join(QStringLiteral(", "));
        if (isOwnInstrument(instrument->name))
            parts << tr("My files (%1.lvinst)").arg(instrument->name.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        const DeluxeMethod* method = deluxeOf(*instrument);
        if (method != nullptr) parts << deluxeTitle();
        m_title->setToolTip(method != nullptr ? deluxeHint(*method) : QString());
        m_title->setText(QStringLiteral("<b>%1</b> · %2")
                             .arg(shownTitle(*instrument).toHtmlEscaped(), parts.join(QStringLiteral(" · ")).toHtmlEscaped()));
        const int layers = static_cast<int>(instrument->layers.size());
        const QString number = layers == 1 ? tr("1 layer.") : tr("%1 layers.").arg(layers);
        m_sentence->setText(instrument->description.isEmpty() ? number
                                                          : QStringLiteral("%1 %2").arg(shownDescription(*instrument), number));
    }
    const bool present = instrument != nullptr;
    m_play->setEnabled(present);
    m_pitch->setEnabled(present);
    m_favorite->setEnabled(present);
    {
        const QSignalBlocker rest(m_favorite);
        m_favorite->setChecked(present && isFavorite(instrument->name));
    }
    m_use->setEnabled(present && !m_target.isEmpty());
    m_use->setToolTip(m_target.isEmpty() ? tr("Open an instrument pattern first")
                                       : tr("Use this instrument in the pattern %1").arg(m_target));
}

void InstrumentPalette::showMenu(QPoint place)
{
    QTreeWidgetItem* entry = m_tree->itemAt(place);
    if (entry == nullptr || entry->data(0, kRoleSoundRef).toString().isEmpty()) return;
    m_tree->setCurrentItem(entry);
    const QString soundRef = selected();
    QMenu menu(this);
    QAction* use = menu.addAction(tr("Use"));
    use->setEnabled(!m_target.isEmpty());
    connect(use, &QAction::triggered, this, [this] { (void)useSelected(); });
    connect(menu.addAction(tr("Play")), &QAction::triggered, this, [this] { (void)audition(); });
    QAction* favorite = menu.addAction(isFavorite(soundRef) ? tr("Remove from Favorites") : tr("Add to Favorites"));
    connect(favorite, &QAction::triggered, this, [this, soundRef] { setFavorite(!isFavorite(soundRef)); });
    if (isOwnInstrument(soundRef))
    {
        menu.addSeparator();
        const QString file = ownFile(soundRef.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        connect(menu.addAction(tr("Show in folder")), &QAction::triggered, this, [file] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(file).absolutePath()));
        });
        connect(menu.addAction(tr("Delete")), &QAction::triggered, this, [this, file] {
            const Instrument* instrument = findInstrument(selected());
            if (QMessageBox::question(this, tr("Instruments"),
                                      tr("Delete your instrument %1?\nA pattern that uses it falls silent.\n%2")
                                          .arg(instrument != nullptr ? instrument->title : QString(),
                                               QDir::toNativeSeparators(file))) == QMessageBox::Yes)
                (void)deleteSelected();
        });
    }
    lumi::ui::showMenu(menu, m_tree->viewport()->mapToGlobal(place));
}

void InstrumentPalette::undo()
{
    Q_EMIT undoRequested(false);
}

void InstrumentPalette::redo()
{
    Q_EMIT undoRequested(true);
}

void InstrumentPalette::hideEvent(QHideEvent* event)
{
    QSettings().setValue(QLatin1String(kGeometry), saveGeometry());
    QWidget::hideEvent(event);
}

bool InstrumentPalette::eventFilter(QObject* object, QEvent* event)
{
    // from the search with the down arrow into the tree; Enter uses what is selected
    if (object == m_search && event->type() == QEvent::KeyPress)
    {
        const auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Down)
        {
            m_tree->setFocus();
            if (m_tree->currentItem() == nullptr)
                for (const QString& row : rows())
                    if (!row.startsWith(QLatin1Char('[')) && select(row)) break;
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter)
        {
            (void)useSelected();
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

}  // namespace lumi::loop
