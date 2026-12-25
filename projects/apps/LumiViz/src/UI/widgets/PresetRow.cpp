/**
 * @file PresetRow.cpp
 * @brief Preset row of the "Effect Chain" and "Karaoke" panels (S89)
 */

#include "UI/widgets/PresetRow.hpp"

#include "UI/widgets/PresetTypeIcons.hpp"

#include <QComboBox>
#include <QEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>

namespace lumi::ui
{

namespace
{
/// Heading in the dropdown: not selectable.
void headerLine(QComboBox* combo, const QString& text)
{
    combo->addItem(text);
    if (auto* model = qobject_cast<QStandardItemModel*>(combo->model()))
        if (QStandardItem* item = model->item(combo->count() - 1))
        {
            item->setFlags(Qt::NoItemFlags);
            QFont f = item->font();
            f.setItalic(true);
            item->setFont(f);
        }
}

/// Mark of the entry "start afresh" (it carries no path).
constexpr int kNewRole = Qt::UserRole + 1;
}  // namespace

PresetRow::PresetRow(PresetKind kind, QWidget* parent)
    : QWidget(parent)
    , m_kind(kind)
    , m_noName(kind == PresetKind::Chain ? tr("(new effect chain)") : tr("(karaoke layer)"))
{
    // Two rows: dropdown and ★ at the top, the buttons below — in one row
    // it would be wider than a panel set narrow (S78 contract:
    // the panel then scrolls sideways, "Save As…" would be outside).
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(4);
    auto* top = new QHBoxLayout();
    m_layout = new QHBoxLayout();
    outer->addLayout(top);
    outer->addLayout(m_layout);
    top->addWidget(new QLabel(tr("Preset:"), this));

    m_combo = new QComboBox(this);
    m_combo->setObjectName(QStringLiteral("presetZeileCombo"));
    m_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_combo->setMinimumContentsLength(14);
    m_combo->setToolTip(tr("The running preset, your favorites and the ten presets used last. "
                           "Choosing one loads it at once."));
    // the mouse wheel must not load anything (decision 1a)
    m_combo->setFocusPolicy(Qt::StrongFocus);
    m_combo->installEventFilter(this);
    top->addWidget(m_combo, 1);

    m_star = new QToolButton(this);
    m_star->setObjectName(QStringLiteral("presetZeileStern"));
    m_star->setText(QString::fromUtf8("★"));
    m_star->setCheckable(true);
    m_star->setToolTip(tr("Favorite: keep the running preset in this list"));
    top->addWidget(m_star);

    auto* loadButton = new QPushButton(tr("Load…"), this);
    loadButton->setObjectName(QStringLiteral("presetZeileLaden"));
    auto* save = new QPushButton(tr("Save"), this);
    save->setObjectName(QStringLiteral("presetZeileSpeichern"));
    save->setToolTip(tr("Save into the running preset file. Asks for a place if there is "
                           "none yet, or if the file is not yours to overwrite."));
    auto* saveAs = new QPushButton(tr("Save As…"), this);
    saveAs->setObjectName(QStringLiteral("presetZeileSpeichernAls"));
    for (QPushButton* b : {loadButton, save, saveAs}) m_layout->addWidget(b);
    m_layout->addStretch(1);

    connect(m_combo, &QComboBox::activated, this, [this](int index) {
        const QString filePath = m_combo->itemData(index).toString();
        if (m_combo->itemData(index, kNewRole).toBool())
        {
            // first back to the running one: if the confirmation about
            // unsaved changes is declined, it is still shown
            buildList();
            emit fresh();
            return;
        }
        if (index == 0 || filePath.isEmpty())
        {
            buildList();  // header row or the running preset: nothing to do
            return;
        }
        if (!QFileInfo::exists(filePath))
        {
            // the file no longer exists: out of both lists
            PresetLists::forget(m_kind, filePath);
            buildList();
            emit listsChanged();
            return;
        }
        emit loadFile(filePath);
        // if loading was cancelled, the running preset is shown here again
        buildList();
    });
    connect(m_star, &QToolButton::toggled, this, [this](bool on) {
        if (m_running.isEmpty()) return;
        PresetLists::setFavorite(m_kind, m_running, on);
        buildList();
        emit listsChanged();
    });
    connect(loadButton, &QPushButton::clicked, this, [this] { emit loadDialog(); });
    connect(save, &QPushButton::clicked, this, [this] { emit savePreset(false); });
    connect(saveAs, &QPushButton::clicked, this, [this] { emit savePreset(true); });

    buildList();
}

bool PresetRow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_combo && event->type() == QEvent::Wheel)
    {
        event->ignore();
        return true;  // swallowed: no loading by scrolling through
    }
    return QWidget::eventFilter(watched, event);
}

void PresetRow::setRunning(const QString& filePath)
{
    m_running = filePath.isEmpty() ? QString() : PresetLists::normal(filePath);
    buildList();
}

void PresetRow::setChanged(bool changed)
{
    if (m_changed == changed) return;
    m_changed = changed;
    // only the first row changes — do not rebuild the open list
    m_combo->setItemText(0, (m_running.isEmpty() ? m_noName
                                                 : QFileInfo(m_running).completeBaseName()) +
                                (m_changed ? QStringLiteral(" *") : QString()));
}

void PresetRow::refresh()
{
    buildList();
}

void PresetRow::setOperable(bool on)
{
    for (QWidget* w : findChildren<QWidget*>()) w->setEnabled(on);
    if (on) m_star->setEnabled(!m_running.isEmpty());  // no favorite without a running preset
}

void PresetRow::appendButton(QWidget* button)
{
    button->setParent(this);
    m_layout->insertWidget(m_layout->count() - 1, button);  // before the spacer
}

void PresetRow::setNoNameText(const QString& text)
{
    m_noName = text;
    buildList();
}

void PresetRow::setNewEntry(const QString& text)
{
    m_newEntry = text;
    buildList();
}

void PresetRow::buildList()
{
    const QSignalBlocker rest(m_combo);
    const QSignalBlocker quietStar(m_star);
    m_combo->clear();

    // Row 0: the running preset
    const QString name =
        m_running.isEmpty() ? m_noName : QFileInfo(m_running).completeBaseName();
    m_combo->addItem(name + (m_changed ? QStringLiteral(" *") : QString()), m_running);
    m_combo->setItemData(0, m_running.isEmpty() ? QString() : m_running, Qt::ToolTipRole);

    // Row 1 (S93): start afresh — always there, before favorites and recent ones
    if (!m_newEntry.isEmpty())
    {
        m_combo->addItem(m_newEntry);
        m_combo->setItemData(1, true, kNewRole);
        m_combo->setItemData(1, tr("Starts an empty chain for a new preset. Asks first if the "
                                   "running one has unsaved changes."),
                             Qt::ToolTipRole);
    }

    const bool icons = !presetIconDir().isEmpty();
    const auto entries = [&](const QStringList& paths) {
        for (const QString& filePath : paths)
        {
            const QFileInfo fi(filePath);
            if (icons)
                m_combo->addItem(presetTypeIconForSuffix(fi.suffix()), fi.completeBaseName(), filePath);
            else
                m_combo->addItem(fi.completeBaseName(), filePath);
            const int i = m_combo->count() - 1;
            m_combo->setItemData(i, filePath, Qt::ToolTipRole);
            if (!fi.exists())  // missing: gray, drops out of the list when clicked
                m_combo->setItemData(i, QColor(Qt::gray), Qt::ForegroundRole);
        }
    };
    const QStringList favorites = PresetLists::favorites(m_kind);
    if (!favorites.isEmpty())
    {
        headerLine(m_combo, tr("— Favorites —"));
        entries(favorites);
    }
    const QStringList mostRecent = PresetLists::mostRecent(m_kind);
    if (!mostRecent.isEmpty())
    {
        headerLine(m_combo, tr("— Recent —"));
        entries(mostRecent);
    }
    m_combo->setCurrentIndex(0);

    m_star->setEnabled(!m_running.isEmpty());
    m_star->setChecked(!m_running.isEmpty() && PresetLists::isFavorite(m_kind, m_running));
}

}  // namespace lumi::ui
