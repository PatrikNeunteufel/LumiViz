/**
 * @file KitFenster.cpp
 * @brief Loop: das Fenster Kits (Stufe 21c)
 */

#include "loop/KitWindow.hpp"

#include "UI/dialogs/PaketDialoge.hpp"
#include "loop/Instrument.hpp"  // holeInstrument, eigenerName, kEigenVorsatz
#include "loop/InstrumentPalette.hpp"
#include "loop/Kit.hpp"  // bibliotheksKlaenge
#include "loop/SoundSelection.hpp"
#include "loop/Sample.hpp"
#include "loop/SamplePrompt.hpp"

#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QTableWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

namespace lumi::loop
{

namespace
{

const char* const kSampleFolder = "loop/lastSampleDir";  // derselbe Ordner wie im Drum-Editor
constexpr int kListWidth = 210;
constexpr int kUsersByName = 4;  ///< so viele Loops stehen bei „Used by" beim Namen

enum Column : int
{
    kColumnRole = 0,
    kColumnSound,
    kColumnVolume,
    kColumnPan,
    kColumnPlay,
    kColumnCount
};

/// Ein Schloss fuer die mitgelieferten Kits, in der Farbe des Texts gezeichnet.
QIcon makeLockIcon(const QColor& color)
{
    QPixmap image(16, 16);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.6));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(QRectF(4.8, 2.0, 6.4, 8.0), 0, 180 * 16);  // der Buegel
    painter.drawLine(QPointF(4.8, 6.0), QPointF(4.8, 8.0));
    painter.drawLine(QPointF(11.2, 6.0), QPointF(11.2, 8.0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(3.0, 7.5, 10.0, 7.0), 1.5, 1.5);  // der Koerper
    return QIcon(image);
}

/// `user:mein_kit` → `mein_kit`; leer = kein eigenes Kit.
QString ownCore(const QString& soundRef)
{
    return soundRef.startsWith(QLatin1String(kOwnPrefix)) ? soundRef.mid(static_cast<int>(qstrlen(kOwnPrefix)))
                                                            : QString();
}

/// Der Platz einer Rolle in der Reihenfolge der Rollen: Art, dann Nummer.
std::pair<int, int> slotOf(const QString& role)
{
    const std::optional<Role> loaded = readRole(role);
    if (!loaded) return {1000, 0};
    return {static_cast<int>(roleKinds().indexOf(loaded->art)), loaded->number};
}

}  // namespace

KitWindow::KitWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopKits"));
    setWindowTitle(tr("Kits"));
    setupUI();
}

void KitWindow::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);

    // --- Kopf: „Kits", rechts Undo und Redo
    auto* header = new QHBoxLayout;
    auto* name = new QLabel(tr("Kits"), this);
    QFont bold = name->font();
    bold.setBold(true);
    bold.setPointSizeF(bold.pointSizeF() * 1.2);
    name->setFont(bold);
    header->addWidget(name);
    header->addStretch(1);
    m_undo = new QToolButton(this);
    m_undo->setObjectName(QStringLiteral("kitsUndo"));
    m_undo->setText(tr("Undo"));
    m_undo->setToolTip(tr("Undo the last change to this kit (Ctrl+Z)"));
    m_redo = new QToolButton(this);
    m_redo->setObjectName(QStringLiteral("kitsRedo"));
    m_redo->setText(tr("Redo"));
    m_redo->setToolTip(tr("Redo (Ctrl+Y)"));
    header->addWidget(m_undo);
    header->addWidget(m_redo);
    mainLayout->addLayout(header);

    auto* center = new QHBoxLayout;
    // --- links die Liste
    auto* left = new QVBoxLayout;
    m_list = new QTreeWidget(this);
    m_list->setObjectName(QStringLiteral("kitsList"));
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->setFixedWidth(kListWidth);
    left->addWidget(m_list, 1);
    auto* listButtons = new QHBoxLayout;
    m_duplicate = new QPushButton(tr("Duplicate"), this);
    m_duplicate->setObjectName(QStringLiteral("kitsDuplicate"));
    m_duplicate->setToolTip(tr("Makes your own copy of this kit, as it is now"));
    m_rename = new QPushButton(tr("Rename"), this);
    m_rename->setObjectName(QStringLiteral("kitsRename"));
    m_rename->setToolTip(tr("Changes the name shown for your kit. Loops that use it still find it"));
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setObjectName(QStringLiteral("kitsDelete"));
    m_delete->setToolTip(tr("Deletes your kit. Loops that used it keep their sounds"));
    listButtons->addWidget(m_duplicate);
    listButtons->addWidget(m_rename);
    listButtons->addWidget(m_delete);
    left->addLayout(listButtons);
    center->addLayout(left);

    // --- rechts das gewaehlte Kit
    auto* right = new QVBoxLayout;
    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("kitsTitle"));
    QFont titleFont = m_title->font();
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("kitsReadOnly"));
    m_hint->setWordWrap(true);
    {
        QPalette gray = m_hint->palette();
        gray.setColor(QPalette::WindowText, gray.color(QPalette::PlaceholderText));
        m_hint->setPalette(gray);
    }
    right->addWidget(m_title);
    right->addWidget(m_hint);
    m_table = new QTableWidget(0, kColumnCount, this);
    m_table->setObjectName(QStringLiteral("kitsRoles"));
    m_table->setHorizontalHeaderLabels({tr("Role"), tr("Sound"), tr("Volume"), tr("Pan"), QString()});
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // Anmerkung Patrik zu K8 a: die Spalte Sound nimmt den freien Platz
    QHeaderView* columns = m_table->horizontalHeader();
    columns->setSectionResizeMode(kColumnRole, QHeaderView::Fixed);
    columns->setSectionResizeMode(kColumnSound, QHeaderView::Stretch);
    columns->setSectionResizeMode(kColumnVolume, QHeaderView::Fixed);
    columns->setSectionResizeMode(kColumnPan, QHeaderView::Fixed);
    columns->setSectionResizeMode(kColumnPlay, QHeaderView::Fixed);
    m_table->setColumnWidth(kColumnRole, 76);
    m_table->setColumnWidth(kColumnVolume, 92);
    m_table->setColumnWidth(kColumnPan, 92);
    m_table->setColumnWidth(kColumnPlay, 32);
    m_table->verticalHeader()->setDefaultSectionSize(28);
    right->addWidget(m_table, 1);
    auto* roleButtons = new QHBoxLayout;
    m_newRole = new QPushButton(tr("Add role"), this);
    m_newRole->setObjectName(QStringLiteral("kitsAddRole"));
    m_newRole->setToolTip(tr("Adds a role to the kit — choose its sound in the row"));
    // ein Knopf mit Menue zeichnet den Pfeil selbst (wie der Knopf Kit im Drum-Editor)
    auto* roleMenu = new QMenu(m_newRole);
    m_newRole->setMenu(roleMenu);
    connect(roleMenu, &QMenu::aboutToShow, this, [this, roleMenu] { fillRoleMenu(roleMenu); });
    m_removeRole = new QPushButton(tr("Remove role"), this);
    m_removeRole->setObjectName(QStringLiteral("kitsRemoveRole"));
    m_all = new QPushButton(tr("Play all"), this);
    m_all->setObjectName(QStringLiteral("kitsPlayAll"));
    m_all->setToolTip(tr("Plays every role once, one per beat"));
    roleButtons->addWidget(m_newRole);
    roleButtons->addWidget(m_removeRole);
    roleButtons->addStretch(1);
    roleButtons->addWidget(m_all);
    right->addLayout(roleButtons);
    center->addLayout(right, 1);
    mainLayout->addLayout(center, 1);

    // --- Fuss
    auto* foot = new QHBoxLayout;
    m_users = new QLabel(this);
    m_users->setObjectName(QStringLiteral("kitsUsedBy"));
    m_users->setWordWrap(true);
    m_close = new QPushButton(tr("Close"), this);
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("kitsSave"));
    m_save->setDefault(true);
    m_publish = new QPushButton(tr("Publish..."), this);
    m_publish->setObjectName(QStringLiteral("kitsPublish"));
    m_publish->setToolTip(tr("Pass the kit on as one file, with the instruments and samples of your own it uses"));
    foot->addWidget(m_users, 1);
    foot->addWidget(m_close);
    foot->addWidget(m_save);
    foot->addWidget(m_publish);
    mainLayout->addLayout(foot);

    connect(m_undo, &QToolButton::clicked, this, [this] { (void)undo(); });
    connect(m_redo, &QToolButton::clicked, this, [this] { (void)redo(); });
    auto* back = new QShortcut(QKeySequence::Undo, this);
    connect(back, &QShortcut::activated, this, [this] { (void)undo(); });
    auto* before = new QShortcut(QKeySequence::Redo, this);
    connect(before, &QShortcut::activated, this, [this] { (void)redo(); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* fresh) {
        const QString soundRef = fresh != nullptr ? fresh->data(0, Qt::UserRole).toString() : QString();
        if (soundRef.isEmpty() || soundRef == m_kit.name) return;
        if (mayLeave())
            (void)select(soundRef);
        else
            buildList();  // die Liste steht wieder auf dem offenen Kit
    });
    connect(m_duplicate, &QPushButton::clicked, this, [this] { (void)duplicate(); });
    connect(m_rename, &QPushButton::clicked, this, &KitWindow::askAndRename);
    connect(m_delete, &QPushButton::clicked, this, &KitWindow::askAndDelete);
    connect(m_removeRole, &QPushButton::clicked, this, [this] { (void)removeRole(row()); });
    connect(m_all, &QPushButton::clicked, this, [this] { (void)playAll(); });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &KitWindow::showButtons);
    connect(m_close, &QPushButton::clicked, this, &QWidget::close);
    connect(m_save, &QPushButton::clicked, this, [this] {
        if (save().isEmpty())
            QMessageBox::warning(this, tr("Kits"), tr("Could not save the kit %1").arg(m_kit.title));
    });
    // Publish (Publish_Konzept.md P2 a): das gewaehlte Kit, wie es gespeichert ist
    connect(m_publish, &QPushButton::clicked, this, [this] {
        const QString file = lumi::package::fileOfRef(lumi::package::Art::Kit, m_kit.name, {});
        if (file.isEmpty())  // ein mitgeliefertes: die Meldung, kein Speichern
        {
            lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Kit, file, false);
            return;
        }
        lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Kit, file, changed(), [this, file] {
            return save().isEmpty() ? QString() : file;
        });
    });
    resize(880, 520);
}

// --- die Liste ---------------------------------------------------------------

void KitWindow::reloadList()
{
    buildList();
}

void KitWindow::buildList()
{
    const QSignalBlocker rest(m_list);
    m_list->clear();
    const QIcon lockIcon = makeLockIcon(QWidget::palette().color(QPalette::PlaceholderText));
    QTreeWidgetItem* open = nullptr;
    const auto section = [&](const QString& title, const std::vector<DrumKit>& kits, bool bundled) {
        if (kits.empty()) return;
        auto* header = new QTreeWidgetItem(m_list, {title});
        header->setFlags(Qt::ItemIsEnabled);
        QFont bold = header->font(0);
        bold.setBold(true);
        header->setFont(0, bold);
        for (const DrumKit& kit : kits)
        {
            auto* entry = new QTreeWidgetItem(m_list, {kit.title});
            entry->setData(0, Qt::UserRole, kit.name);
            entry->setToolTip(0, kit.description);
            if (bundled) entry->setIcon(0, lockIcon);
            if (kit.name == m_kit.name) open = entry;
        }
    };
    section(tr("Built-in kits"), bundledKits(), true);
    section(tr("My kits"), ownKits(), false);
    if (open != nullptr)
    {
        m_list->setCurrentItem(open);
        m_list->scrollToItem(open);
    }
}

QStringList KitWindow::listRows() const
{
    QStringList rows;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem* entry = m_list->topLevelItem(i);
        const QString soundRef = entry->data(0, Qt::UserRole).toString();
        if (soundRef.isEmpty())
            rows << QStringLiteral("[%1]").arg(entry->text(0));
        else
            rows << (soundRef == m_kit.name ? QStringLiteral("*") : QString()) + soundRef;
    }
    return rows;
}

void KitWindow::openFile(const QString& soundRef)
{
    if (!soundRef.isEmpty() && soundRef == m_kit.name)
    {
        buildList();  // eigene koennen dazugekommen sein
        showAll();
        return;
    }
    if (!mayLeave())
    {
        buildList();
        return;
    }
    if (select(soundRef)) return;
    // das Kit gibt es nicht (oder keins genannt): das erste der Liste
    if (!bundledKits().empty())
        (void)select(bundledKits().front().name);
    else if (const std::vector<DrumKit> own = ownKits(); !own.empty())
        (void)select(own.front().name);
    else
    {
        buildList();
        showAll();
    }
}

bool KitWindow::select(const QString& soundRef)
{
    DrumKit kit;
    if (soundRef.isEmpty() || !holeKit(soundRef, kit)) return false;
    m_kit = kit;
    m_template = kit;
    m_undoStack.clear();
    m_before.clear();
    m_table->setRowCount(0);  // ein anderes Kit: die Zeilen von vorn
    m_rows.clear();
    computeUsers();
    buildList();
    showAll();
    if (!m_kit.sounds.empty()) selectRow(0);
    return true;
}

void KitWindow::setKitSounds(const QStringList& sounds)
{
    m_kitSounds = sounds;
    showAll();
}

void KitWindow::setOpenLoop(const Loop& loop)
{
    m_open = loop;
    m_hasOpen = true;
    computeUsers();
    m_users->setText(m_userText);
}

QString KitWindow::duplicate()
{
    if (m_kit.name.isEmpty()) return {};
    // „808 copy", „808 copy 2", …: der erste Titel, dessen Datei es noch nicht gibt
    const QString basis = tr("%1 copy").arg(m_kit.title);
    QString title = basis;
    QString name = ownName(title);
    for (int n = 2; n < 1000 && (ownKitFile(name).isEmpty() || QFileInfo::exists(ownKitFile(name))); ++n)
    {
        title = QStringLiteral("%1 %2").arg(basis).arg(n);
        name = ownName(title);
    }
    const QString file = ownKitFile(name);
    if (file.isEmpty() || QFileInfo::exists(file)) return {};
    DrumKit copy = m_kit;
    copy.title = title;
    copy.name = QLatin1String(kOwnPrefix) + name;
    if (!saveKit(file, copy)) return {};
    // die Kopie ist offen, wie sie geschrieben ist (Pfade, wie sie wieder gelesen werden)
    Q_EMIT kitsChanged();
    (void)select(copy.name);
    return copy.name;
}

bool KitWindow::renameTo(const QString& title)
{
    const QString core = ownCore(m_kit.name);
    const QString clean = title.trimmed();
    if (core.isEmpty() || clean.isEmpty()) return false;
    // geschrieben wird, was gespeichert war — mit dem neuen Titel; Aenderungen von Hand bleiben offen
    DrumKit file = m_template;
    file.title = clean;
    if (!saveKit(ownKitFile(core), file)) return false;
    m_template.title = clean;
    m_kit.title = clean;
    for (DrumKit& status : m_undoStack) status.title = clean;
    for (DrumKit& status : m_before) status.title = clean;
    Q_EMIT saved(m_kit.name);
    buildList();
    showAll();
    return true;
}

bool KitWindow::deleteKit()
{
    const QString core = ownCore(m_kit.name);
    const QString file = core.isEmpty() ? QString() : ownKitFile(core);
    if (file.isEmpty() || !QFile::remove(file)) return false;
    m_kit = DrumKit{};
    m_template = DrumKit{};
    Q_EMIT kitsChanged();
    openFile(QString());
    return true;
}

void KitWindow::askAndRename()
{
    bool ok = false;
    const QString title = QInputDialog::getText(this, tr("Rename kit"), tr("Name of the kit:"), QLineEdit::Normal,
                                                m_kit.title, &ok);
    if (!ok || title.trimmed().isEmpty() || title.trimmed() == m_kit.title) return;
    if (!renameTo(title)) QMessageBox::warning(this, tr("Kits"), tr("Could not rename the kit %1").arg(m_kit.title));
}

void KitWindow::askAndDelete()
{
    if (ownCore(m_kit.name).isEmpty()) return;
    if (QMessageBox::question(this, tr("Delete kit"),
                              tr("Delete your kit %1? Loops that use it keep their sounds; their Kit button then "
                                 "shows (not found).")
                                  .arg(m_kit.title)) != QMessageBox::Yes)
        return;
    if (!deleteKit()) QMessageBox::warning(this, tr("Kits"), tr("Could not delete the kit %1").arg(m_kit.title));
}

bool KitWindow::mayLeave()
{
    if (!changed() || isWriteProtected()) return true;
    const QMessageBox::StandardButton choice =
        QMessageBox::question(this, tr("Kits"), tr("Save the changes to %1?").arg(m_kit.title),
                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (choice == QMessageBox::Cancel) return false;
    if (choice == QMessageBox::Save) return !save().isEmpty();
    m_kit = m_template;  // verworfen
    m_undoStack.clear();
    m_before.clear();
    showAll();
    return true;
}

void KitWindow::closeEvent(QCloseEvent* event)
{
    if (!mayLeave())
    {
        event->ignore();
        return;
    }
    QWidget::closeEvent(event);
}

// --- das offene Kit ------------------------------------------------------------

bool KitWindow::isWriteProtected() const
{
    return ownCore(m_kit.name).isEmpty();
}

QString KitWindow::hintLine() const
{
    if (m_kit.name.isEmpty()) return tr("No kit is open");
    return isWriteProtected() ? tr("Built-in, read-only — Duplicate makes your own copy") : QString();
}

int KitWindow::row() const
{
    const QList<QTableWidgetSelectionRange> ranges = m_table->selectedRanges();
    return ranges.isEmpty() ? -1 : ranges.front().topRow();
}

void KitWindow::selectRow(int row)
{
    if (row < 0 || row >= m_table->rowCount())
        m_table->clearSelection();
    else
        m_table->selectRow(row);
    showButtons();
}

void KitWindow::showAll()
{
    m_title->setText(m_kit.title);
    m_title->setToolTip(m_kit.description);
    const QString hint = hintLine();
    m_hint->setText(hint);
    m_hint->setVisible(!hint.isEmpty());
    m_users->setText(m_userText);
    setWindowTitle(changed() ? tr("Kits — %1 *").arg(m_kit.title) : tr("Kits — %1").arg(m_kit.title));
    showTable();
    showButtons();
}

void KitWindow::showTable()
{
    const int selected = row();
    const int count = static_cast<int>(m_kit.sounds.size());
    // Dieselben Rollen in derselben Reihenfolge: die Zeilen an Ort und Stelle
    // nachstellen. Neu gebaut wird nur, wenn sich die Rollen aendern — eine
    // Auswahl, die gerade meldet, darf nicht unter ihrem Aufruf geloescht werden.
    bool same = m_table->rowCount() == count && static_cast<int>(m_rows.size()) == count;
    for (int z = 0; same && z < count; ++z)
        same = m_table->item(z, kColumnRole) != nullptr &&
                 m_table->item(z, kColumnRole)->text() == m_kit.sounds[static_cast<std::size_t>(z)].role;
    if (!same)
    {
        const QSignalBlocker rest(m_table);
        m_table->setRowCount(0);
        m_rows.clear();
        m_table->setRowCount(count);
        for (int z = 0; z < count; ++z)
        {
            Row parts;
            auto* role = new QTableWidgetItem(m_kit.sounds[static_cast<std::size_t>(z)].role);
            m_table->setItem(z, kColumnRole, role);
            for (const int column : {kColumnSound, kColumnVolume, kColumnPan, kColumnPlay})
                m_table->setItem(z, column, new QTableWidgetItem);  // damit ein Klick daneben die Zeile waehlt
            parts.sound = new SoundSelection;
            parts.sound->setObjectName(QStringLiteral("kitsSound%1").arg(z));
            parts.loudness = new QSlider(Qt::Horizontal);
            parts.loudness->setRange(0, 100);
            parts.loudness->setToolTip(tr("Volume of this role"));
            parts.pan = new QSlider(Qt::Horizontal);
            parts.pan->setRange(-100, 100);
            parts.pan->setToolTip(tr("Pan: left to right"));
            parts.play = new QToolButton;
            parts.play->setObjectName(QStringLiteral("kitsPlay%1").arg(z));
            parts.play->setText(QString::fromUtf8("\xE2\x96\xB6"));  // ▶
            parts.play->setAutoRaise(true);
            parts.play->setToolTip(tr("Play this role"));
            m_table->setCellWidget(z, kColumnSound, parts.sound);
            m_table->setCellWidget(z, kColumnVolume, parts.loudness);
            m_table->setCellWidget(z, kColumnPan, parts.pan);
            m_table->setCellWidget(z, kColumnPlay, parts.play);
            connect(parts.sound, &QComboBox::activated, this, [this, z, selection = parts.sound](int index) {
                selectRow(z);
                soundSelected(z, selection->itemData(index).toString());
            });
            connect(parts.play, &QToolButton::clicked, this, [this, z] {
                selectRow(z);
                (void)playRole(z);
            });
            // ein Schieber meldet beim Loslassen — nicht jeden Pixel als Schritt fuer Undo
            const auto slider = [this, z](QSlider* control, bool pan) {
                const auto notify = [this, z, control, pan] {
                    if (pan)
                        (void)setPan(z, control->value() / 100.0);
                    else
                        (void)setLoudness(z, control->value() / 100.0);
                };
                connect(control, &QSlider::sliderPressed, this, [this, z] { selectRow(z); });
                connect(control, &QSlider::sliderReleased, this, notify);
                connect(control, &QSlider::valueChanged, this, [control, notify] {
                    if (!control->isSliderDown()) notify();
                });
            };
            slider(parts.loudness, false);
            slider(parts.pan, true);
            m_rows.push_back(parts);
        }
        if (selected >= 0 && count > 0) m_table->selectRow(std::min(selected, count - 1));
    }
    const bool changeable = !isWriteProtected();
    const QStringList own = ownSamples();  // einmal gelesen, fuer alle Zeilen
    const QStringList library = librarySounds();
    for (int z = 0; z < count; ++z)
    {
        const KitSound& sound = m_kit.sounds[static_cast<std::size_t>(z)];
        Row& parts = m_rows[static_cast<std::size_t>(z)];
        parts.sound->fill(asTrack(sound), m_kitSounds, own, library, false);
        parts.sound->setEnabled(changeable);
        const QSignalBlocker a(parts.loudness);
        const QSignalBlocker b(parts.pan);
        if (!parts.loudness->isSliderDown()) parts.loudness->setValue(static_cast<int>(std::lround(sound.loudness * 100.0)));
        if (!parts.pan->isSliderDown()) parts.pan->setValue(static_cast<int>(std::lround(sound.pan * 100.0)));
        parts.loudness->setEnabled(changeable);
        parts.pan->setEnabled(changeable);
        parts.play->setEnabled(!asTrack(sound).isPlaying().isEmpty());
    }
}

void KitWindow::showButtons()
{
    const bool open = !m_kit.name.isEmpty();
    const bool changeable = open && !isWriteProtected();
    m_undo->setEnabled(canUndo());
    m_redo->setEnabled(canRedo());
    m_duplicate->setEnabled(open);
    m_rename->setEnabled(changeable);
    m_delete->setEnabled(changeable);
    m_newRole->setEnabled(changeable);
    m_removeRole->setEnabled(changeable && row() >= 0 && row() < static_cast<int>(m_kit.sounds.size()));
    m_all->setEnabled(std::any_of(m_kit.sounds.begin(), m_kit.sounds.end(),
                                   [](const KitSound& k) { return !asTrack(k).isPlaying().isEmpty(); }));
    m_save->setEnabled(changeable && changed());
    const int selected = row();
    m_removeRole->setToolTip(selected >= 0 && selected < static_cast<int>(m_kit.sounds.size())
                               ? tr("Removes %1 from the kit").arg(m_kit.sounds[static_cast<std::size_t>(selected)].role)
                               : tr("Choose a row first"));
}

bool KitWindow::change(const std::function<void(DrumKit&)>& tu)
{
    if (isWriteProtected()) return false;
    DrumKit fresh = m_kit;
    tu(fresh);
    if (fresh == m_kit)
    {
        showAll();  // eine Auswahl, die dasselbe noch einmal nennt, steht wieder richtig
        return false;
    }
    m_undoStack.push_back(m_kit);
    m_before.clear();
    m_kit = std::move(fresh);
    showAll();
    return true;
}

bool KitWindow::changeRow(int row, const std::function<void(KitSound&)>& tu)
{
    if (row < 0 || row >= static_cast<int>(m_kit.sounds.size())) return false;
    return change([&](DrumKit& kit) { tu(kit.sounds[static_cast<std::size_t>(row)]); });
}

bool KitWindow::setSound(int row, const QString& sound)
{
    return changeRow(row, [&sound](KitSound& k) {
        k.sound = sound;
        // die Rolle spielt wieder einen Klang: kein Instrument, Note und Length auf der Vorgabe
        k.instrument.clear();
        k.coreTracks.clear();
        k.height = KitSound().height;
        k.durationMs = kTrackDurationMs;
    });
}

bool KitWindow::setInstrument(int row, const QString& soundRef)
{
    if (soundRef.isEmpty()) return false;
    return changeRow(row, [&soundRef](KitSound& k) {
        const bool first = k.instrument.isEmpty();
        // Stufe 34h-5: die Spielweise gehoert zum Instrument — ein anderes faengt ohne sie an
        if (k.instrument != soundRef) k.coreTracks.clear();
        k.instrument = soundRef;
        if (!first) return;  // ein anderes Instrument: Note und Length bleiben
        Instrument instrument;
        k.height = holeInstrument(soundRef, instrument) ? InstrumentPalette::pitchForKind(instrument.art) : KitSound().height;
        k.durationMs = kTrackDurationMs;
    });
}

bool KitWindow::setLoudness(int row, double loudness)
{
    return changeRow(row, [loudness](KitSound& k) { k.loudness = std::clamp(loudness, 0.0, 1.0); });
}

bool KitWindow::setPan(int row, double pan)
{
    return changeRow(row, [pan](KitSound& k) { k.pan = std::clamp(pan, -1.0, 1.0); });
}

QStringList KitWindow::freeRoles() const
{
    // je Art die naechste Nummer hinter der hoechsten vergebenen (K5 a)
    std::map<QString, int> highest;
    for (const KitSound& k : m_kit.sounds)
        if (const std::optional<Role> r = readRole(k.role)) highest[r->art] = std::max(highest[r->art], r->number);
    QStringList free;
    for (const QString& art : roleKinds()) free << roleText({art, highest[art] + 1});
    return free;
}

int KitWindow::addRole(const QString& role)
{
    const std::optional<Role> loaded = readRole(role);
    if (!loaded || isWriteProtected()) return -1;
    const QString text = roleText(*loaded);
    if (std::any_of(m_kit.sounds.begin(), m_kit.sounds.end(), [&text](const KitSound& k) { return k.role == text; }))
        return -1;
    // an ihren Platz: nach der Reihenfolge der Arten, dann der Nummer
    const auto slot = std::find_if(m_kit.sounds.begin(), m_kit.sounds.end(),
                                    [&text](const KitSound& k) { return slotOf(text) < slotOf(k.role); });
    const int row = static_cast<int>(slot - m_kit.sounds.begin());
    KitSound fresh;
    fresh.role = text;
    if (!change([&](DrumKit& kit) { kit.sounds.insert(kit.sounds.begin() + row, fresh); })) return -1;
    selectRow(row);
    return row;
}

bool KitWindow::removeRole(int row)
{
    if (row < 0 || row >= static_cast<int>(m_kit.sounds.size())) return false;
    const bool path = change([row](DrumKit& kit) { kit.sounds.erase(kit.sounds.begin() + row); });
    if (path) selectRow(std::min(row, static_cast<int>(m_kit.sounds.size()) - 1));
    return path;
}

void KitWindow::fillRoleMenu(QMenu* menu)
{
    menu->clear();
    for (const QString& role : freeRoles()) menu->addAction(role, this, [this, role] { (void)addRole(role); });
}

bool KitWindow::undo()
{
    if (m_undoStack.empty()) return false;
    m_before.push_back(m_kit);
    m_kit = m_undoStack.back();
    m_undoStack.pop_back();
    showAll();
    return true;
}

bool KitWindow::redo()
{
    if (m_before.empty()) return false;
    m_undoStack.push_back(m_kit);
    m_kit = m_before.back();
    m_before.pop_back();
    showAll();
    return true;
}

QString KitWindow::save()
{
    const QString core = ownCore(m_kit.name);
    const QString file = core.isEmpty() ? QString() : ownKitFile(core);
    if (file.isEmpty() || !saveKit(file, m_kit)) return {};
    m_template = m_kit;
    Q_EMIT saved(m_kit.name);
    showAll();
    return m_kit.name;
}

// --- Klang, Anspielen, Used by -------------------------------------------------

Track KitWindow::asTrack(const KitSound& sound)
{
    Track lane;
    lane.name = sound.role;
    lane.role = sound.role;
    lane.sound = sound.sound;
    lane.instrument = sound.instrument;
    lane.height = sound.height;
    lane.durationMs = sound.durationMs;
    lane.coreTracks = sound.coreTracks;
    lane.loudness = sound.loudness;
    lane.pan = sound.pan;
    return lane;
}

bool KitWindow::playRole(int row)
{
    if (row < 0 || row >= static_cast<int>(m_kit.sounds.size())) return false;
    const Track lane = asTrack(m_kit.sounds[static_cast<std::size_t>(row)]);
    if (lane.isPlaying().isEmpty()) return false;
    Q_EMIT auditionRequested({lane});
    return true;
}

bool KitWindow::playAll()
{
    std::vector<Track> lanes;
    for (const KitSound& sound : m_kit.sounds)
        if (Track lane = asTrack(sound); !lane.isPlaying().isEmpty()) lanes.push_back(std::move(lane));
    if (lanes.empty()) return false;
    Q_EMIT auditionRequested(lanes);
    return true;
}

QStringList KitWindow::soundLines(int row) const
{
    const SoundSelection* selection = soundSelection(row);
    return selection != nullptr ? selection->rows() : QStringList{};
}

SoundSelection* KitWindow::soundSelection(int row) const
{
    return row >= 0 && row < static_cast<int>(m_rows.size()) ? m_rows[static_cast<std::size_t>(row)].sound : nullptr;
}

void KitWindow::soundSelected(int row, const QString& choice)
{
    if (choice == kSoundSelectionCurrent || choice == kSoundSelectionHeader) return;
    if (choice == kSoundSelectionFile)
    {
        askForSampleFile(row);
        return;
    }
    if (choice == kSoundSelectionInstrument)
    {
        showTable();  // die Auswahl zeigt wieder, was die Rolle spielt — geaendert wird im Fenster
        (void)openPalette(row);
        return;
    }
    (void)setSound(row, choice);
}

void KitWindow::askForSampleFile(int row)
{
    QSettings settings;
    const QString filePath =
        QFileDialog::getOpenFileName(this, tr("Choose sample"), settings.value(QLatin1String(kSampleFolder)).toString(),
                                     tr("Audio (*.wav *.mp3 *.flac *.ogg);;All files (*)"));
    if (filePath.isEmpty())
    {
        showTable();  // die Auswahl steht wieder auf dem Klang der Rolle
        return;
    }
    settings.setValue(QLatin1String(kSampleFolder), QFileInfo(filePath).absolutePath());
    // Entscheid S2 a: kopieren oder am Ort lassen — dieselbe Frage wie im Drum-Editor
    const SampleCopy choice = selectSampleCopy(this, filePath, tr("Without a copy the kit names the file at"),
                                               QStringLiteral("kitSampleCopyDialog"));
    if (choice == SampleCopy::Ask)
    {
        showTable();  // abgebrochen
        return;
    }
    if (!takeSampleFile(row, filePath, choice == SampleCopy::Copy))
    {
        QMessageBox::warning(this, tr("Sample"), tr("Could not copy %1 to My samples").arg(QDir::toNativeSeparators(filePath)));
        showTable();
    }
}

bool KitWindow::takeSampleFile(int row, const QString& filePath, bool copy)
{
    const QString soundRef = copy ? addToOwn(filePath) : filePath;
    if (soundRef.isEmpty()) return false;
    (void)setSound(row, soundRef);
    return true;
}

bool KitWindow::openPalette(int row, bool showWindow)
{
    if (isWriteProtected() || row < 0 || row >= static_cast<int>(m_kit.sounds.size())) return false;
    if (m_palette == nullptr)
    {
        m_palette = new InstrumentPalette(this);
        // Use: das Instrument kommt in die Rolle, fuer die das Fenster gerade waehlt
        connect(m_palette, &InstrumentPalette::useRequested, this,
                [this](const QString& soundRef) { (void)setInstrument(m_paletteRow, soundRef); });
        connect(m_palette, &InstrumentPalette::toneRequested, this, &KitWindow::instrumentToneRequested);
        // Ctrl+Z / Ctrl+Y im Fenster Instruments: hier gilt das Undo des Kits
        connect(m_palette, &InstrumentPalette::undoRequested, this, [this](bool isRedo) {
            (void)(isRedo ? redo() : undo());
        });
    }
    m_paletteRow = row;
    const KitSound& sound = m_kit.sounds[static_cast<std::size_t>(row)];
    m_palette->setTarget(tr("kit %1").arg(m_kit.title), sound.role);
    if (showWindow)
        m_palette->showInFront();
    else
        m_palette->reread();
    if (!sound.instrument.isEmpty())
        (void)m_palette->select(sound.instrument);
    else
        (void)m_palette->showKind(QStringLiteral("drums"));
    return true;
}

void KitWindow::computeUsers()
{
    if (m_kit.name.isEmpty())
    {
        m_userText.clear();
        return;
    }
    // die Loops, die LumiViz kennt: die mitgelieferten, die zuletzt geoeffneten und der offene
    QStringList users = loopsWithKit(m_kit.name, bundledLoopFiles() + recentlyOpenedLoops());
    if (m_hasOpen && namesKit(m_open, m_kit.name)) users.prepend(tr("the open loop"));
    const QString counted = tr("built-in loops, the open one and the last %1 opened").arg(kRecentLoopsMax);
    if (users.isEmpty())
    {
        m_userText = tr("Not used by any loop LumiViz knows (%1)").arg(counted);
        return;
    }
    QString list = users.mid(0, kUsersByName).join(QStringLiteral(", "));
    if (users.size() > kUsersByName) list = tr("%1 and %2 more").arg(list).arg(users.size() - kUsersByName);
    m_userText = tr("Used by: %1 · counted: %2").arg(list, counted);
}

}  // namespace lumi::loop
