/**
 * @file PresetZeile.cpp
 * @brief Preset-Zeile der Panels „Effect Chain" und „Karaoke" (S89)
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
/// Ueberschrift im Dropdown: nicht waehlbar.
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

/// Merkmal des Eintrags „neu anfangen" (er traegt keinen Pfad).
constexpr int kNewRole = Qt::UserRole + 1;
}  // namespace

PresetRow::PresetRow(PresetArt art, QWidget* parent)
    : QWidget(parent)
    , m_art(art)
    , m_noName(art == PresetArt::Chain ? tr("(new effect chain)") : tr("(karaoke layer)"))
{
    // Zwei Reihen: oben Dropdown und ★, darunter die Knoepfe — in einer Reihe
    // waere die Zeile breiter als ein schmal gestelltes Panel (S78-Vertrag:
    // das Panel scrollt dann seitlich, „Save As…" laege ausserhalb).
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
    // das Mausrad darf nichts laden (Entscheid 1a)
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
            // erst zurueck auf das Laufende: wird die Rueckfrage zu
            // ungespeicherten Aenderungen verneint, steht es weiter da
            buildList();
            emit fresh();
            return;
        }
        if (index == 0 || filePath.isEmpty())
        {
            buildList();  // Kopfzeile oder das laufende Preset: nichts zu tun
            return;
        }
        if (!QFileInfo::exists(filePath))
        {
            // die Datei gibt es nicht mehr: aus beiden Listen
            PresetLists::forget(m_art, filePath);
            buildList();
            emit listsChanged();
            return;
        }
        emit loadFile(filePath);
        // wurde das Laden abgebrochen, steht hier wieder das laufende Preset
        buildList();
    });
    connect(m_star, &QToolButton::toggled, this, [this](bool an) {
        if (m_running.isEmpty()) return;
        PresetLists::setFavorite(m_art, m_running, an);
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
        return true;  // geschluckt: kein Laden durch Blaettern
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
    // nur die erste Zeile aendert sich — nicht die offene Liste neu bauen
    m_combo->setItemText(0, (m_running.isEmpty() ? m_noName
                                                 : QFileInfo(m_running).completeBaseName()) +
                                (m_changed ? QStringLiteral(" *") : QString()));
}

void PresetRow::refresh()
{
    buildList();
}

void PresetRow::setOperable(bool an)
{
    for (QWidget* w : findChildren<QWidget*>()) w->setEnabled(an);
    if (an) m_star->setEnabled(!m_running.isEmpty());  // ohne laufendes Preset kein Favorit
}

void PresetRow::appendButton(QWidget* button)
{
    button->setParent(this);
    m_layout->insertWidget(m_layout->count() - 1, button);  // vor dem Abstandhalter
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

    // Zeile 0: das laufende Preset
    const QString name =
        m_running.isEmpty() ? m_noName : QFileInfo(m_running).completeBaseName();
    m_combo->addItem(name + (m_changed ? QStringLiteral(" *") : QString()), m_running);
    m_combo->setItemData(0, m_running.isEmpty() ? QString() : m_running, Qt::ToolTipRole);

    // Zeile 1 (S93): neu anfangen — immer da, vor Favoriten und Zuletzt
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
            if (!fi.exists())  // fehlt: grau, faellt beim Anklicken aus der Liste
                m_combo->setItemData(i, QColor(Qt::gray), Qt::ForegroundRole);
        }
    };
    const QStringList favorites = PresetLists::favorites(m_art);
    if (!favorites.isEmpty())
    {
        headerLine(m_combo, tr("— Favorites —"));
        entries(favorites);
    }
    const QStringList mostRecent = PresetLists::mostRecent(m_art);
    if (!mostRecent.isEmpty())
    {
        headerLine(m_combo, tr("— Recent —"));
        entries(mostRecent);
    }
    m_combo->setCurrentIndex(0);

    m_star->setEnabled(!m_running.isEmpty());
    m_star->setChecked(!m_running.isEmpty() && PresetLists::isFavorite(m_art, m_running));
}

}  // namespace lumi::ui
