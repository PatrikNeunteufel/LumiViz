/**
 * @file KaraokePanel.cpp
 * @brief Panel der Karaoke-Ebene (S89, KE2)
 */

#include "UI/panels/KaraokePanel.hpp"

#include "UI/PresetLists.hpp"
#include "UI/panels/MultiEffectPanel.hpp"
#include "UI/widgets/PresetRow.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/TrailPresetStore.hpp"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QInputDialog>
#include <QLineEdit>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMutex>
#include <QMutexLocker>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

using lumi::ui::PresetArt;
using lumi::ui::PresetLists;

namespace
{
/// Ordner, in dem die Dateidialoge beginnen: der zuletzt benutzte, sonst der
/// Ordner der Ablage (`<Benutzerdaten>/karaoke`).
QString startFolder()
{
    const QString remembered = QSettings().value(QStringLiteral("karaoke/lastDir")).toString();
    if (!remembered.isEmpty() && QDir(remembered).exists()) return remembered;
    const QString store = MultiEffectVisualizer::karaokeAblage();
    return store.isEmpty() ? QString() : QFileInfo(store).absolutePath();
}

void rememberFolder(const QString& file)
{
    QSettings().setValue(QStringLiteral("karaoke/lastDir"), QFileInfo(file).absolutePath());
}

/// Ist `pfad` die Ablage der laufenden Ebene selbst? Sie ist kein Preset.
bool isStore(const QString& filePath)
{
    const QString store = MultiEffectVisualizer::karaokeAblage();
    return !store.isEmpty() &&
           PresetLists::normal(filePath).compare(PresetLists::normal(store), Qt::CaseInsensitive) == 0;
}

/// Die laufende Ebene in ihre Ablage schreiben (ausserhalb des Render-Mutex).
void writeStore(const lumi::multieffect::ChainNode& layer)
{
    const QString store = MultiEffectVisualizer::karaokeAblage();
    if (store.isEmpty()) return;
    QDir().mkpath(QFileInfo(store).absolutePath());
    (void)lumi::multieffect::saveChainToFile(layer, store);
}
}  // namespace

KaraokePanel::KaraokePanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, "karaoke", tr("Karaoke"), parent)
{
    setupUI();
}

KaraokePanel::Target KaraokePanel::target()
{
    return Target{m_editor->host(), m_editor->renderMutex(), eventBus(), this};
}

void KaraokePanel::setupUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    // --- Hauptschalter (bis S88 unter Settings → Audio)
    m_switch = new QCheckBox(tr("Karaoke on"), this);
    m_switch->setObjectName(QStringLiteral("karaokeSchalter"));
    m_switch->setChecked(QSettings().value(QStringLiteral("karaoke/enabled"), false).toBool());
    m_switch->setToolTip(
        tr("Shows the lyrics of the playing track on top of every preset, without a "
           "Lyrics node in the chain. If the preset has its own enabled Lyrics node, the "
           "preset wins and the layer steps back."));
    connect(m_switch, &QCheckBox::toggled, this,
            [this](bool an) { setKaraokeOn(eventBus(), an); });
    auto* header = new QHBoxLayout();
    header->addWidget(m_switch);
    m_state = new QLabel(this);
    m_state->setObjectName(QStringLiteral("karaokeZustand"));
    m_state->setToolTip(
        tr("The running preset has its own enabled Lyrics node. It shows the lyrics its own "
           "way, and the karaoke layer steps back while it runs."));
    header->addWidget(m_state, 1);
    root->addLayout(header);
    auto* bar = new QTimer(this);
    bar->setInterval(500);
    connect(bar, &QTimer::timeout, this, [this] { updateState(); });
    bar->start();

    // --- Preset-Zeile: wie im Panel „Effect Chain" (Auftrag Patrik S89)
    m_presetRow = new lumi::ui::PresetRow(PresetArt::Karaoke, this);
    m_presetRow->setRunning(PresetLists::runningKaraokePreset());
    auto* defaultValue = new QPushButton(tr("Default"), this);
    defaultValue->setObjectName(QStringLiteral("karaokeVorgabe"));
    defaultValue->setToolTip(tr("Back to the built-in look of the karaoke layer."));
    m_presetRow->appendButton(defaultValue);
    root->addWidget(m_presetRow);

    connect(m_presetRow, &lumi::ui::PresetRow::loadFile, this, [this](const QString& filePath) {
        // Cancel in der Rueckfrage ist kein Ladefehler
        if (!mayReplaceKaraoke(target(), tr("Load Karaoke Preset"))) return;
        QStringList report;
        if (!loadKaraokeFile(target(), filePath, &report))
            QMessageBox::warning(
                this, tr("Karaoke preset"),
                tr("Could not load:\n%1\n%2").arg(filePath, report.join(QLatin1Char('\n'))));
    });
    connect(m_presetRow, &lumi::ui::PresetRow::loadDialog, this, [this] {
        if (!mayReplaceKaraoke(target(), tr("Load Karaoke Preset"))) return;
        const QString filePath = QFileDialog::getOpenFileName(
            this, tr("Load Karaoke Preset"), startFolder(),
            tr("LumiViz Karaoke Preset (*.lvkar);;All Files (*)"));
        if (filePath.isEmpty()) return;
        rememberFolder(filePath);
        QStringList report;
        if (!loadKaraokeFile(target(), filePath, &report))
            QMessageBox::warning(
                this, tr("Karaoke preset"),
                tr("Could not load:\n%1\n%2").arg(filePath, report.join(QLatin1Char('\n'))));
    });
    connect(m_presetRow, &lumi::ui::PresetRow::savePreset, this,
            [this](bool saveAs) { (void)saveKaraoke(target(), saveAs); });
    connect(m_presetRow, &lumi::ui::PresetRow::listsChanged, this, [this] {
        if (IEventBus* bus = eventBus()) bus->publish(PresetListsChangedEvent{});
    });
    connect(defaultValue, &QPushButton::clicked, this, [this] { applyDefaults(); });

    // --- Reiter: 1 Lyrics, 2 Lyrics Trail — beides das Ketten-Panel im
    //     eingeschraenkten Modus (K2 a)
    m_tabs = new QTabWidget(this);
    m_editor = new MultiEffectPanel(services(), MultiEffectPanel::KaraokeLyrics{}, m_tabs);
    m_tabs->addTab(m_editor, tr("Lyrics"));

    auto* trailPage = new QWidget(m_tabs);
    auto* trailLayout = new QVBoxLayout(trailPage);
    trailLayout->setContentsMargins(0, 6, 0, 0);
    m_trailSwitch = new QCheckBox(tr("Trail on"), trailPage);
    m_trailSwitch->setObjectName(QStringLiteral("karaokeTrailSchalter"));
    m_trailSwitch->setToolTip(
        tr("The line that just ended drifts away behind the running line. The list below "
           "works on the trail image only; the Lyrics Trail at its end is fixed."));
    trailLayout->addWidget(m_trailSwitch);

    // --- Trail-Presets (S92): nur die Trail-Liste, nach Namen
    auto* presetRow = new QHBoxLayout();
    presetRow->addWidget(new QLabel(tr("Trail preset:"), trailPage));
    m_trailPresets = new QComboBox(trailPage);
    m_trailPresets->setObjectName(QStringLiteral("karaokeTrailPreset"));
    m_trailPresets->setFocusPolicy(Qt::StrongFocus);  // das Mausrad wechselt nichts
    m_trailPresets->installEventFilter(this);
    m_trailPresets->setToolTip(
        tr("Trail presets: the list below as a whole, including the Lyrics Trail at its end. "
           "Choosing one replaces the trail only — font, colours and position of the line "
           "stay. Built-in presets come first, your own follow below the line."));
    presetRow->addWidget(m_trailPresets, 1);
    auto* trailSaveButton = new QPushButton(tr("Save As…"), trailPage);
    trailSaveButton->setObjectName(QStringLiteral("karaokeTrailSaveAs"));
    trailSaveButton->setToolTip(tr("Saves the trail list as your own trail preset under a name."));
    presetRow->addWidget(trailSaveButton);
    m_trailDelete = new QPushButton(tr("Delete"), trailPage);
    m_trailDelete->setObjectName(QStringLiteral("karaokeTrailDelete"));
    m_trailDelete->setToolTip(
        tr("Deletes the selected trail preset. Only your own presets can be deleted."));
    presetRow->addWidget(m_trailDelete);
    trailLayout->addLayout(presetRow);

    connect(m_trailPresets, &QComboBox::activated, this, [this](int index) {
        const QString name = m_trailPresets->itemData(index).toString();
        if (name.isEmpty()) return;  // die Kopfzeile „(unsaved) …" / „(custom)"
        // eine Liste, die zu keinem Preset passt, ginge mit der Auswahl verloren
        if (!trailFitsPreset() &&
            QMessageBox::question(this, tr("Trail preset"),
                                  tr("The current trail is not saved as a trail preset. "
                                     "Replace it with \"%1\"?")
                                      .arg(name)) != QMessageBox::Yes)
        {
            m_trailStatus.clear();
            fillTrailPresets();  // die Auswahl zurueckstellen
            return;
        }
        if (!loadTrailPreset(name))
            QMessageBox::warning(this, tr("Trail preset"), tr("Could not load \"%1\".").arg(name));
    });
    connect(trailSaveButton, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString suggestion =
            trailPresetName().isEmpty() ? tr("My Trail") : trailPresetName();
        const QString name = QInputDialog::getText(this, tr("Save Trail Preset"), tr("Name:"),
                                                   QLineEdit::Normal, suggestion, &ok);
        if (!ok) return;
        const auto present = lumi::multieffect::trailpresets::finde(
            lumi::multieffect::nodepresets::sanitize(name));
        if (!present.path.isEmpty() && !present.builtin &&
            QMessageBox::question(this, tr("Save Trail Preset"),
                                  tr("\"%1\" exists. Overwrite it?").arg(present.name)) !=
                QMessageBox::Yes)
            return;
        if (!saveTrailPreset(name))
            QMessageBox::warning(this, tr("Save Trail Preset"),
                                 tr("Could not save \"%1\".").arg(name));
    });
    connect(m_trailDelete, &QPushButton::clicked, this, [this] {
        const QString name = m_trailPresets->currentData().toString();
        if (name.isEmpty()) return;
        if (QMessageBox::question(this, tr("Delete Trail Preset"),
                                  tr("Delete your trail preset \"%1\"?").arg(name)) !=
            QMessageBox::Yes)
            return;
        (void)deleteTrailPreset(name);
    });
    connect(m_trailPresets, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        const auto e =
            lumi::multieffect::trailpresets::finde(m_trailPresets->currentData().toString());
        m_trailDelete->setEnabled(!e.path.isEmpty() && !e.builtin);
    });

    m_trail = new MultiEffectPanel(services(), MultiEffectPanel::KaraokeTrail{}, trailPage);
    trailLayout->addWidget(m_trail, 1);
    m_tabs->addTab(trailPage, tr("Lyrics Trail"));
    root->addWidget(m_tabs, 1);

    connect(m_trailSwitch, &QCheckBox::toggled, this, [this](bool an) {
        if (m_trail->hasHost() && m_trail->rootOn() != an) m_trail->setRootOn(an);
    });
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
        syncTrailSwitch();
        fillTrailPresets();
    });

    syncTrailSwitch();
    fillTrailPresets();

    if (IEventBus* bus = eventBus())
    {
        // Menue oder Tastenkuerzel haben geschaltet: der Haken zieht nach
        m_eventSubscriptions.push_back(bus->subscribeScoped<KaraokeEnabledChangedEvent>(
            [this](const KaraokeEnabledChangedEvent& e) {
                const QSignalBlocker rest(m_switch);
                m_switch->setChecked(e.enabled);
                updateState();
            }));
        // Die Ebene wurde ersetzt (Laden im Panel, Doppelklick auf ein .lvkar
        // im Effect Browser): beide Reiter neu lesen
        m_eventSubscriptions.push_back(bus->subscribeScoped<KaraokeLayerChangedEvent>(
            [this](const KaraokeLayerChangedEvent&) {
                m_editor->rereadTree();
                m_trail->rereadTree();
                syncTrailSwitch();
                // das Karaoke-Preset bringt seinen eigenen Trail mit: von
                // welchem Trail-Preset er stammt, wird neu gesucht
                QSettings().remove(QStringLiteral("karaoke/currentTrailPreset"));
                m_trailStatus.clear();
                fillTrailPresets();
                m_presetRow->setChanged(false);
                m_presetRow->setRunning(PresetLists::runningKaraokePreset());
            }));
        m_eventSubscriptions.push_back(bus->subscribeScoped<PresetListsChangedEvent>(
            [this](const PresetListsChangedEvent&) {
                m_presetRow->setRunning(PresetLists::runningKaraokePreset());
                // S141: nach dem Speichern gilt die Ebene als ungeaendert — der Stern geht gleich,
                // nicht erst mit dem naechsten Takt (sonst stand „Abend *" bis zu 500 ms zu lange)
                updateState();
            }));
    }
}

void KaraokePanel::setKaraokeOn(IEventBus* bus, bool an)
{
    QSettings().setValue(QStringLiteral("karaoke/enabled"), an);
    MultiEffectVisualizer::setKaraokeEbene(an);
    if (bus != nullptr) bus->publish(KaraokeEnabledChangedEvent{an});
}

// =============================================================================
// Karaoke-Presets
// =============================================================================

bool KaraokePanel::loadKaraokeFile(const Target& target, const QString& filePath, QStringList* report)
{
    if (target.host == nullptr || target.mutex == nullptr) return false;
    lumi::multieffect::ChainNode layer;
    {
        QMutexLocker lock(target.mutex);
        if (!target.host->ladeKaraokeDatei(filePath, report)) return false;  // merkt den Stand selbst
        layer = target.host->karaokeKette();
    }
    writeStore(layer);  // das geladene Preset ist jetzt die laufende Ebene
    PresetLists::setRunningKaraokePreset(filePath);
    PresetLists::rememberUsed(PresetArt::Karaoke, filePath);
    if (target.bus != nullptr)
    {
        target.bus->publish(KaraokeLayerChangedEvent{});
        target.bus->publish(PresetListsChangedEvent{});
    }
    return true;
}

bool KaraokePanel::loadAndShowKaraokeFile(const Target& target, const QString& filePath,
                                            QStringList* report)
{
    if (!loadKaraokeFile(target, filePath, report)) return false;
    if (!MultiEffectVisualizer::karaokeEbene()) setKaraokeOn(target.bus, true);
    return true;
}

bool KaraokePanel::saveKaraokeTo(const Target& target, const QString& filePath)
{
    if (target.host == nullptr || target.mutex == nullptr || filePath.isEmpty()) return false;
    if (isStore(filePath)) return false;  // die laufende Ebene ist kein Preset
    lumi::multieffect::ChainNode layer;
    {
        QMutexLocker lock(target.mutex);
        layer = target.host->karaokeKette();
    }
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    if (!lumi::multieffect::saveChainToFile(layer, filePath)) return false;
    {
        QMutexLocker lock(target.mutex);
        target.host->merkeKaraokeStand();  // ab jetzt gilt die Ebene als gespeichert
    }
    PresetLists::setRunningKaraokePreset(filePath);
    PresetLists::rememberUsed(PresetArt::Karaoke, filePath);
    if (target.bus != nullptr) target.bus->publish(PresetListsChangedEvent{});
    return true;
}

bool KaraokePanel::saveKaraoke(const Target& target, bool saveAs)
{
    if (target.host == nullptr || target.mutex == nullptr) return false;
    const QString running = PresetLists::runningKaraokePreset();
    QString filePath;
    if (!saveAs && !running.isEmpty() && QFileInfo::exists(running))
    {
        filePath = running;  // „Save": das laufende Karaoke-Preset, ohne Dialog
    }
    else
    {
        const QString suggestion =
            !running.isEmpty() ? running
                               : startFolder() + QStringLiteral("/Karaoke") + QLatin1String(kExtension);
        filePath = QFileDialog::getSaveFileName(target.parent, tr("Save Karaoke Preset"), suggestion,
                                            tr("LumiViz Karaoke Preset (*.lvkar)"));
        if (filePath.isEmpty()) return false;
        if (!filePath.endsWith(QLatin1String(kExtension), Qt::CaseInsensitive))
            filePath += QLatin1String(kExtension);
        rememberFolder(filePath);
    }
    if (isStore(filePath))
    {
        QMessageBox::information(
            target.parent, tr("Save Karaoke Preset"),
            tr("This file is the running karaoke layer itself — it saves on its own. "
               "Please choose another name."));
        return false;
    }
    if (!saveKaraokeTo(target, filePath))
    {
        QMessageBox::warning(target.parent, tr("Save Karaoke Preset"),
                             tr("Could not save:\n%1").arg(filePath));
        return false;
    }
    return true;
}

bool KaraokePanel::mayReplaceKaraoke(const Target& target, const QString& title)
{
    if (target.host == nullptr || target.mutex == nullptr) return true;
    bool changed = false;
    {
        QMutexLocker lock(target.mutex);
        changed = target.host->karaokeGeaendert();
    }
    if (!changed) return true;

    const QString running = PresetLists::runningKaraokePreset();
    const QString name =
        running.isEmpty() ? tr("The karaoke layer") : QFileInfo(running).fileName();
    QMessageBox prompt(target.parent);
    prompt.setIcon(QMessageBox::Question);
    prompt.setWindowTitle(title);
    prompt.setText(tr("%1 has unsaved changes.").arg(name));
    prompt.setInformativeText(tr("Save them before continuing?"));
    prompt.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    prompt.setDefaultButton(QMessageBox::Save);
    switch (prompt.exec())
    {
        case QMessageBox::Save: return saveKaraoke(target, false);  // abgebrochen = zurueck
        case QMessageBox::Discard: return true;
        default: return false;
    }
}

bool KaraokePanel::loadFile(const QString& filePath)
{
    if (!mayReplaceKaraoke(target(), tr("Load Karaoke Preset"))) return false;
    return loadKaraokeFile(target(), filePath);
}

void KaraokePanel::applyDefaults()
{
    if (!mayReplaceKaraoke(target(), tr("Default Karaoke Layer"))) return;
    m_editor->karaokeDefaults();  // setzt, liest neu, schreibt die Ablage
    m_trail->rereadTree();
    syncTrailSwitch();
    QSettings().remove(QStringLiteral("karaoke/currentTrailPreset"));
    m_trailStatus.clear();
    fillTrailPresets();
    PresetLists::setRunningKaraokePreset(QString());
    m_presetRow->setChanged(false);
    m_presetRow->setRunning(QString());
}

// =============================================================================
// Zustand
// =============================================================================

void KaraokePanel::updateState()
{
    if (!isVisible()) return;  // die Abfragen nehmen den Render-Mutex — nur wenn man es sieht
    const bool back = MultiEffectVisualizer::karaokeEbene() && m_editor->chainShowsLyrics();
    m_state->setText(back ? tr("Preset shows its own lyrics") : QString());
    const Target z = target();
    if (z.host != nullptr && z.mutex != nullptr)
    {
        bool changed = false;
        {
            QMutexLocker lock(z.mutex);
            changed = z.host->karaokeGeaendert();
        }
        m_presetRow->setChanged(changed);
    }
    // die Trail-Zeile: „(unsaved) – Name", sobald die Liste vom Preset abweicht
    if (!m_trailPresets->view()->isVisible()) fillTrailPresets();
}

// =============================================================================
// Trail-Presets (S92)
// =============================================================================

namespace
{
const QString kTrailPresetKey = QStringLiteral("karaoke/currentTrailPreset");

/// Die Trail-Liste der Ebene (Kind 1) als Kopie; false = keine Ebene.
bool trailListOf(const KaraokePanel::Target& target, lumi::multieffect::ChainNode& out)
{
    if (target.host == nullptr || target.mutex == nullptr) return false;
    QMutexLocker lock(target.mutex);
    const auto& children = target.host->karaokeKette().children;
    if (children.size() < 2) return false;
    out = children[1];
    return true;
}
}  // namespace

QString KaraokePanel::trailPresetName()
{
    return QSettings().value(kTrailPresetKey).toString();
}

bool KaraokePanel::trailFitsPreset()
{
    namespace tp = lumi::multieffect::trailpresets;
    const tp::Entry e = tp::finde(trailPresetName());
    lumi::multieffect::ChainNode now;
    lumi::multieffect::ChainNode preset;
    return !e.path.isEmpty() && trailListOf(target(), now) &&
           tp::load(e.path, preset, nullptr) && tp::gleich(now, preset);
}

bool KaraokePanel::loadTrailPreset(const QString& name)
{
    namespace tp = lumi::multieffect::trailpresets;
    const Target z = target();
    const tp::Entry e = tp::finde(name);
    lumi::multieffect::ChainNode list;
    if (z.host == nullptr || z.mutex == nullptr || e.path.isEmpty() ||
        !tp::load(e.path, list, nullptr))
        return false;
    lumi::multieffect::ChainNode layer;
    {
        QMutexLocker lock(z.mutex);
        if (!z.host->setzeKaraokeTrailListe(std::move(list))) return false;
        layer = z.host->karaokeKette();
    }
    writeStore(layer);
    QSettings().setValue(kTrailPresetKey, e.name);
    m_trail->rereadTree();
    syncTrailSwitch();
    m_trailStatus.clear();
    fillTrailPresets();
    return true;
}

bool KaraokePanel::saveTrailPreset(const QString& name)
{
    namespace tp = lumi::multieffect::trailpresets;
    lumi::multieffect::ChainNode list;
    QString filePath;
    if (!trailListOf(target(), list) || !tp::save(name, list, &filePath)) return false;
    QSettings().setValue(kTrailPresetKey, QFileInfo(filePath).completeBaseName());
    m_trailStatus.clear();
    fillTrailPresets();
    return true;
}

bool KaraokePanel::deleteTrailPreset(const QString& name)
{
    namespace tp = lumi::multieffect::trailpresets;
    if (!tp::remove(tp::finde(name))) return false;
    // die Liste der Ebene bleibt, wie sie ist — sie gehoert nur zu keinem
    // Preset mehr (ausser, ein mitgeliefertes gleichen Namens kommt zum Vorschein)
    if (QString::compare(trailPresetName(), name, Qt::CaseInsensitive) == 0 &&
        tp::finde(name).path.isEmpty())
        QSettings().remove(kTrailPresetKey);
    m_trailStatus.clear();
    fillTrailPresets();
    return true;
}

void KaraokePanel::fillTrailPresets()
{
    namespace tp = lumi::multieffect::trailpresets;
    const std::vector<tp::Entry> all = tp::list();
    lumi::multieffect::ChainNode now;
    const bool da = trailListOf(target(), now);
    QString name = trailPresetName();
    bool fits = da && trailFitsPreset();
    // noch kein Name gemerkt (erste Benutzung, nach Default oder einem
    // Karaoke-Preset): passt die Liste zu einem Preset, traegt sie dessen Namen.
    // Nur ohne Namen — sonst laese jeder Takt alle Dateien, solange die Liste
    // von ihrem Preset abweicht.
    if (da && !fits && name.isEmpty())
        for (const tp::Entry& e : all)
        {
            lumi::multieffect::ChainNode preset;
            if (!tp::load(e.path, preset, nullptr) || !tp::gleich(now, preset)) continue;
            name = e.name;
            fits = true;
            QSettings().setValue(kTrailPresetKey, name);
            break;
        }
    QString status = name + QLatin1Char('|') + QString::number(fits) + QString::number(da);
    for (const tp::Entry& e : all) status += QLatin1Char('|') + e.name + (e.builtin ? 'b' : 'u');
    if (status == m_trailStatus) return;
    m_trailStatus = status;

    const QSignalBlocker rest(m_trailPresets);
    m_trailPresets->clear();
    m_trailPresets->setEnabled(da);
    if (!fits)
        m_trailPresets->addItem(
            name.isEmpty() || tp::finde(name).path.isEmpty() ? tr("(custom)")
                                                              : tr("(unsaved) – %1").arg(name),
            QString());
    bool tick = false;
    int choice = fits ? -1 : 0;
    for (const tp::Entry& e : all)
    {
        if (!e.builtin && !tick && m_trailPresets->count() > 0)
        {
            m_trailPresets->insertSeparator(m_trailPresets->count());
            tick = true;
        }
        m_trailPresets->addItem(e.name, e.name);
        if (fits && QString::compare(e.name, name, Qt::CaseInsensitive) == 0)
            choice = m_trailPresets->count() - 1;
    }
    m_trailPresets->setCurrentIndex(std::max(0, choice));
    const tp::Entry selected = tp::finde(m_trailPresets->currentData().toString());
    m_trailDelete->setEnabled(da && !selected.path.isEmpty() && !selected.builtin);
}

bool KaraokePanel::eventFilter(QObject* watched, QEvent* event)
{
    // wie die Preset-Zeile: das Mausrad ueber dem Dropdown wechselt kein Preset
    if (watched == m_trailPresets && event->type() == QEvent::Wheel)
    {
        event->ignore();
        return true;
    }
    return PanelBase::eventFilter(watched, event);
}

void KaraokePanel::syncTrailSwitch()
{
    const bool da = m_trail->hasHost();
    m_trailSwitch->setEnabled(da);
    if (!da) return;
    const QSignalBlocker rest(m_trailSwitch);
    m_trailSwitch->setChecked(m_trail->rootOn());
}

void KaraokePanel::showEvent(QShowEvent* event)
{
    PanelBase::showEvent(event);
    syncTrailSwitch();
    fillTrailPresets();
}
