/**
 * @file MuteButton.cpp
 * @brief Composer: the mute button and the dialog of the mute profiles (S101)
 */

#include "composer/MuteButton.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include "audio/IAudioPlayer.hpp"
#include "composer/FormPresets.hpp"
#include "services/ServiceContainer.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QVBoxLayout>

namespace lumi::composer
{

// =============================================================================
// The button
// =============================================================================

MuteButton::MuteButton(ServiceContainer& services, QWidget* parent)
    : QPushButton(tr("Mute"), parent), m_services(services)
{
    setObjectName(QStringLiteral("muteKnopf"));
    setCheckable(true);
    // pressed = lowered: clearly visible, even out of the corner of the eye
    setStyleSheet(QStringLiteral("QPushButton:checked { background-color: #b0461f; color: white; }"));
    MuteSwitch& switchControl = MuteSwitch::instance();
    connect(this, &QPushButton::clicked, this, [this](bool muted) { toggleMute(muted); });
    connect(&switchControl, &MuteSwitch::toggled, this, [this](bool) { showStatus(); });
    showStatus();
}

void MuteButton::toggleMute(bool muted)
{
    MuteSwitch& switchControl = MuteSwitch::instance();
    switchControl.setPlayer(m_services.tryResolve<IAudioPlayer>());
    switchControl.toggle(muted);
    showStatus();
}

void MuteButton::showStatus()
{
    const MuteSwitch& switchControl = MuteSwitch::instance();
    setChecked(switchControl.muted());
    const QString name = muteprofile::selected();
    const MuteProfile profile = muteprofile::selectedProfile();
    setToolTip(tr("Lowers the sound for an announcement and brings it back — the way the mute "
                  "profile says.\n\n"
                  "Profile: %1 (down to %2 % in %3 s, back in %4 s)\n\n"
                  "It works on everything you hear, with the playlist and with the Composer; this "
                  "button exists in the Player and in the Composer panel, both show the same "
                  "state. The loudspeaker button next to the volume slider is the plain mute and "
                  "stays as it is.\n\n"
                  "Right-click: choose a mute profile, edit the profiles.")
                   .arg(name.isEmpty() ? tr("(default)") : name)
                   .arg(qRound(profile.targetLevel * 100.0))
                   .arg(static_cast<double>(profile.fadeOutMs) / 1000.0, 0, 'f', 1)
                   .arg(static_cast<double>(profile.fadeInMs) / 1000.0, 0, 'f', 1));
}

void MuteButton::selectProfile(const QString& name)
{
    muteprofile::setSelected(name);
    MuteSwitch::instance().loadProfile();
}

void MuteButton::openProfiles()
{
    MuteProfileDialog dialog(this);
    dialog.exec();
    MuteSwitch::instance().loadProfile();
    showStatus();
}

void MuteButton::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu menu(this);
    const QString selected = muteprofile::selected();
    QAction* defaultValue = menu.addAction(tr("(default)"));
    defaultValue->setCheckable(true);
    defaultValue->setChecked(selected.isEmpty());
    connect(defaultValue, &QAction::triggered, this, [this] {
        selectProfile(QString());
        showStatus();
    });
    for (const muteprofile::Entry& e : muteprofile::list())
    {
        QAction* a = menu.addAction(e.name);
        a->setCheckable(true);
        a->setChecked(QString::compare(e.name, selected, Qt::CaseInsensitive) == 0);
        connect(a, &QAction::triggered, this, [this, name = e.name] {
            selectProfile(name);
            showStatus();
        });
    }
    menu.addSeparator();
    menu.addAction(tr("Edit mute profiles..."), this, [this] { openProfiles(); });
    lumi::ui::showMenu(menu, event->globalPos());
}

// =============================================================================
// The dialog of the profiles
// =============================================================================

namespace
{
/// Entry of the shape list for a shape that is not a preset.
const QString kOwnShape = QStringLiteral("<custom>");
}  // namespace

MuteProfileDialog::MuteProfileDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Mute Profiles"));
    auto* root = new QVBoxLayout(this);

    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel(tr("Profile:"), this));
    m_list = new QComboBox(this);
    m_list->setObjectName(QStringLiteral("muteProfilListe"));
    m_list->setToolTip(tr("The mute profile the Mute button uses. Built-in profiles come first, "
                           "your own follow."));
    top->addWidget(m_list, 1);
    root->addLayout(top);

    auto* fields = new QFormLayout();
    m_level = new QDoubleSpinBox(this);
    m_level->setObjectName(QStringLiteral("mutePegel"));
    m_level->setRange(0.0, 100.0);
    m_level->setDecimals(0);
    m_level->setSuffix(QStringLiteral(" %"));
    m_level->setToolTip(tr("The level the sound is lowered to. 0 % = silent; 20 % keeps the music "
                           "quietly under an announcement."));
    fields->addRow(tr("Level while muted:"), m_level);

    const auto row = [this, fields](const QString& title, QDoubleSpinBox*& duration, QComboBox*& shape,
                                      const char* durationName, const char* nameShape, const QString& tip) {
        auto* series = new QHBoxLayout();
        duration = new QDoubleSpinBox(this);
        duration->setObjectName(QString::fromLatin1(durationName));
        duration->setRange(0.0, 60.0);
        duration->setDecimals(1);
        duration->setSingleStep(0.1);
        duration->setSuffix(QStringLiteral(" s"));
        duration->setToolTip(tip);
        series->addWidget(duration);
        shape = new QComboBox(this);
        shape->setObjectName(QString::fromLatin1(nameShape));
        shape->setToolTip(tr("The curve of this fade — the fade presets of the Composer."));
        for (const formpresets::Entry& e : formpresets::list(ShapeKind::Fade)) shape->addItem(e.name, e.name);
        series->addWidget(shape, 1);
        fields->addRow(title, series);
    };
    row(tr("Fade out:"), m_fadeOut, m_fadeOutShape, "muteAus", "muteAusForm",
          tr("How long the sound takes to go down. 0 = at once."));
    row(tr("Fade in:"), m_fadeIn, m_fadeInShape, "muteEin", "muteEinForm",
          tr("How long the sound takes to come back. 0 = at once."));

    m_visuals = new QCheckBox(tr("Visuals follow"), this);
    m_visuals->setObjectName(QStringLiteral("muteVisuals"));
    m_visuals->setToolTip(tr("Off: the visuals keep reacting to the full music while it is lowered.\n"
                             "On: they calm down with the sound."));
    fields->addRow(QString(), m_visuals);
    root->addLayout(fields);

    auto* bottom = new QHBoxLayout();
    auto* save = new QPushButton(tr("Save As..."), this);
    save->setObjectName(QStringLiteral("muteSaveAs"));
    save->setToolTip(tr("Saves these settings as your own mute profile and selects it."));
    bottom->addWidget(save);
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setObjectName(QStringLiteral("muteDelete"));
    m_delete->setToolTip(tr("Deletes the selected profile. Only your own profiles can be deleted."));
    bottom->addWidget(m_delete);
    bottom->addStretch(1);
    auto* closeButton = new QPushButton(tr("Close"), this);
    closeButton->setDefault(true);
    bottom->addWidget(closeButton);
    root->addLayout(bottom);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_list, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
        muteprofile::setSelected(m_list->currentData().toString());
        loadSelected();
    });
    connect(save, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString suggestion =
            muteprofile::selected().isEmpty() ? tr("My mute") : muteprofile::selected();
        const QString name = QInputDialog::getText(this, tr("Save Mute Profile"), tr("Name:"),
                                                   QLineEdit::Normal, suggestion, &ok);
        if (!ok) return;
        if (!saveAs(name))
            QMessageBox::warning(this, tr("Save Mute Profile"), tr("Could not save \"%1\".").arg(name));
    });
    connect(m_delete, &QPushButton::clicked, this, [this] {
        const muteprofile::Entry e = muteprofile::find(m_list->currentData().toString());
        if (e.filePath.isEmpty() || e.bundled) return;
        if (QMessageBox::question(this, tr("Delete Mute Profile"),
                                  tr("Delete your mute profile \"%1\"?").arg(e.name)) != QMessageBox::Yes)
            return;
        if (muteprofile::deleteKit(e)) muteprofile::setSelected(QString());
        fillList(muteprofile::selected());
        loadSelected();
    });

    fillList(muteprofile::selected());
    loadSelected();
}

void MuteProfileDialog::fillList(const QString& select)
{
    m_list->clear();
    m_list->addItem(tr("(default)"), QString());
    for (const muteprofile::Entry& e : muteprofile::list())
        m_list->addItem(e.bundled ? e.name : tr("%1 (yours)").arg(e.name), e.name);
    int index = 0;
    for (int i = 0; i < m_list->count(); ++i)
        if (QString::compare(m_list->itemData(i).toString(), select, Qt::CaseInsensitive) == 0) index = i;
    m_list->setCurrentIndex(index);
}

void MuteProfileDialog::loadSelected()
{
    showState(muteprofile::selectedProfile());
    const muteprofile::Entry e = muteprofile::find(m_list->currentData().toString());
    m_delete->setEnabled(!e.filePath.isEmpty() && !e.bundled);
}

void MuteProfileDialog::showShape(QComboBox* choice, const LevelShape& shape)
{
    // an earlier "(custom)" entry goes away
    if (const int old = choice->findData(kOwnShape); old >= 0) choice->removeItem(old);
    for (int i = 0; i < choice->count(); ++i)
    {
        LevelShape preset;
        const formpresets::Entry e = formpresets::find(ShapeKind::Fade, choice->itemData(i).toString());
        if (!e.filePath.isEmpty() && formpresets::load(e.filePath, ShapeKind::Fade, preset) && same(preset, shape))
        {
            choice->setCurrentIndex(i);
            return;
        }
    }
    // none of the shapes in the list: it is kept and is called "(custom)"
    choice->addItem(tr("(custom)"), kOwnShape);
    choice->setCurrentIndex(choice->count() - 1);
}

LevelShape MuteProfileDialog::shapeOf(const QComboBox* choice, const LevelShape& fallback)
{
    const QString name = choice->currentData().toString();
    if (name == kOwnShape) return fallback;
    LevelShape shape;
    const formpresets::Entry e = formpresets::find(ShapeKind::Fade, name);
    if (!e.filePath.isEmpty() && formpresets::load(e.filePath, ShapeKind::Fade, shape)) return shape;
    return fallback;
}

void MuteProfileDialog::showState(const MuteProfile& profile)
{
    m_loaded = profile;
    m_level->setValue(profile.targetLevel * 100.0);
    m_fadeOut->setValue(static_cast<double>(profile.fadeOutMs) / 1000.0);
    m_fadeIn->setValue(static_cast<double>(profile.fadeInMs) / 1000.0);
    showShape(m_fadeOutShape, profile.fadeOutShape);
    showShape(m_fadeInShape, profile.fadeInShape);
    m_visuals->setChecked(profile.visualsFollow);
}

MuteProfile MuteProfileDialog::profile() const
{
    MuteProfile p;
    p.targetLevel = m_level->value() / 100.0;
    p.fadeOutMs = static_cast<std::int64_t>(m_fadeOut->value() * 1000.0 + 0.5);
    p.fadeInMs = static_cast<std::int64_t>(m_fadeIn->value() * 1000.0 + 0.5);
    p.fadeOutShape = shapeOf(m_fadeOutShape, m_loaded.fadeOutShape);
    p.fadeInShape = shapeOf(m_fadeInShape, m_loaded.fadeInShape);
    p.visualsFollow = m_visuals->isChecked();
    p.sanitize();
    return p;
}

bool MuteProfileDialog::saveAs(const QString& name)
{
    QString filePath;
    if (!muteprofile::save(name, profile(), &filePath)) return false;
    const QString saved = QFileInfo(filePath).completeBaseName();
    muteprofile::setSelected(saved);
    fillList(saved);
    loadSelected();
    return true;
}

}  // namespace lumi::composer
