/**
 ****************************************************************************************
 * @file   SettingsPanel.cpp
 * @brief  SettingsPanel implementation
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 ****************************************************************************************
 */

#include "UI/panels/SettingsPanel.hpp"
#include "UI/dialogs/BackupDialogs.hpp"
#include "UI/dialogs/PackageDialogs.hpp"  // freezeAudioOf (stage 30i)
#include "UI/managers/ShortcutManager.hpp"
#include "scripting/ScriptFormatter.hpp"  // FormatOptions-Defaults (Editor-Tab, S69)
#include "core/GpuInfo.hpp"
#include "core/GpuPreference.hpp"
#include "core/Bundled.hpp"
#include "core/SearchFolders.hpp"
#include "loop/Sample.hpp"  // "Chosen Sample Files": copy or leave in place (S115)
#include "loop/ToneCache.hpp"  // "Loop Sound Memory": limit, status, Clear (29f)
#include "loop/Freeze.hpp"      // "Frozen Clips": limit, status, Clear frozen clips (30e)
#include "UI/widgets/OperationHelp.hpp"  // the confirmation of Clear frozen clips: can be queried in tests
#include "services/ServiceContainer.hpp"
#include "services/IEventBus.hpp"
#include "services/LiveVideoFeed.hpp"  // Camera tab: approval + test recordings folder (S70)
#include "services/ShortcutRegistry.hpp"
#include "services/events/UIEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "audio/LyricsSource.hpp"  // User folder of the lyrics (S86)
#include "audio/Resume.hpp"  // Resume playback (S88)
#include "UI/dialogs/LyricsAlternativesDialog.hpp"  // Block list of the lyrics (S87)
#include "visualizers/MultiEffectVisualizer.hpp"    // Switch of the karaoke layer (S88)
#include "composer/Session.hpp"                     // Composer seam N9
#include "sichttest/Connection.hpp"                  // the check box for the visual test only with the controller
#include "core/Language.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QTabWidget>
#include <QComboBox>
#include <QCoreApplication>
#include <QKeySequenceEdit>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QProcess>
#include <QSettings>
#include <QSpacerItem>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolTip>
#include <QUrl>
#include <QCamera>                 // Camera tab (S70)
#include <QCameraDevice>
#include <QDateTime>
#include <QFile>
#include <QListWidget>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QMediaRecorder>

#include <algorithm>
#include <cmath>
#include <optional>

#include <BasicLogger.h>

using lumi::core::language::trTable;

// =============================================================================
// Restart
// =============================================================================

namespace
{
/// Starts a new instance and quits this one.
/// Deferred via the event loop, so that the combo signal path returns
/// cleanly before windows and render threads are torn down.
void restartProgram()
{
    QTimer::singleShot(0, qApp, []() {
        const QString exe = QCoreApplication::applicationFilePath();
        QStringList args = QCoreApplication::arguments();
        if (!args.isEmpty())
        {
            args.removeFirst();  // argv[0] is the exe itself
        }
        if (!QProcess::startDetached(exe, args, QDir::currentPath()))
        {
            BasicLogger::logError("SettingsPanel: restart failed to launch (" +
                                  exe.toStdString() + ")");
            return;  // better to keep running than to end without a comment
        }
        QCoreApplication::quit();
    });
}
}  // namespace

// =============================================================================
// GPU preference helpers
// =============================================================================

namespace
{

/// Exe path as the Windows graphics setting expects it as a value name.
std::wstring nativeExePath()
{
    return QDir::toNativeSeparators(QCoreApplication::applicationFilePath())
        .toStdWString();
}

/// GL_RENDERER of a fresh context — the same card on which the visualizer
/// contexts end up. Queried once when the panel is built.
QString activeOpenGlRenderer()
{
    QOffscreenSurface surface;
    surface.create();
    QOpenGLContext context;
    if (!context.create() || !context.makeCurrent(&surface))
    {
        return QObject::tr("unknown");
    }
    const GLubyte* renderer = context.functions()->glGetString(GL_RENDERER);
    const QString name =
        (renderer != nullptr)
            ? QString::fromLatin1(reinterpret_cast<const char*>(renderer))
            : QObject::tr("unknown");
    context.doneCurrent();
    return name;
}

} // anonymous namespace

// =============================================================================
// Construction
// =============================================================================

SettingsPanel::SettingsPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("settings"), tr("Settings"), parent)
{
    setupUI();
    setupConnections();
    populateAudioDevices();
}

// =============================================================================
// IPanel Implementation
// =============================================================================

int SettingsPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

// =============================================================================
// Lifecycle
// =============================================================================

void SettingsPanel::onActivate()
{
    subscribeToEvents();
}

void SettingsPanel::onDeactivate()
{
    unsubscribeFromEvents();
}

// =============================================================================
// Event Subscription
// =============================================================================

void SettingsPanel::subscribeToEvents()
{
    auto* eventBus = services().tryResolve<IEventBus>();
    if (eventBus == nullptr)
    {
        return;
    }
    
    // Listen for frame mode changes from elsewhere
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<FrameModeChangedEvent>(
        [this](const FrameModeChangedEvent& e) {
            if (!m_isUpdating)
            {
                m_isUpdating = true;
                m_pFrameModeCombo->setCurrentIndex(e.mode);
                m_isUpdating = false;
            }
        }));
}

void SettingsPanel::unsubscribeFromEvents()
{
    // RAII handles unsubscribe on destruction; clearing releases them now.
    m_eventSubscriptions.clear();
}

// =============================================================================
// Slots
// =============================================================================

void SettingsPanel::onAudioDeviceChanged(int index)
{
    if (m_isUpdating || index < 0)
    {
        return;
    }
    
    int deviceId = m_pAudioDeviceCombo->itemData(index).toInt();
    
    auto* audioEngine = services().tryResolve<IAudioEngine>();
    if (audioEngine != nullptr)
    {
        audioEngine->setDevice(deviceId);
        BasicLogger::logInfo("SettingsPanel: Audio device changed to: " + 
                             std::to_string(deviceId));
    }
}

void SettingsPanel::onFrameModeChanged(int index)
{
    if (m_isUpdating || index < 0)
    {
        return;
    }
    
    auto* eventBus = services().tryResolve<IEventBus>();
    if (eventBus != nullptr)
    {
        m_isUpdating = true;
        eventBus->publish(FrameModeChangedEvent{index});
        m_isUpdating = false;
        
        BasicLogger::logInfo("SettingsPanel: Frame mode changed to: " + 
                             std::to_string(index));
    }
    
    // Enable/disable target FPS based on mode
    bool isLimited = (index == 0);  // Limited mode
    m_pTargetFpsSpinBox->setEnabled(isLimited);
    
    // Sync VSync checkbox
    m_pVSyncCheckBox->blockSignals(true);
    m_pVSyncCheckBox->setChecked(index == 2);  // VSync mode
    m_pVSyncCheckBox->blockSignals(false);
}

void SettingsPanel::onGpuPreferenceChanged(int index)
{
    if (m_isUpdating || index < 0)
    {
        return;
    }

    const auto mode = static_cast<GpuPreference::Mode>(
        m_pGpuPreferenceCombo->itemData(index).toInt());

    // Unchanged (e.g. programmatic reset) — no restart.
    const auto stored = GpuPreference::readForExecutable(nativeExePath());
    if (stored.value_or(GpuPreference::Mode::Automatic) == mode)
    {
        return;
    }

    if (!GpuPreference::writeForExecutable(nativeExePath(), mode))
    {
        QMessageBox::warning(
            this, tr("Graphics Card"),
            tr("Could not store the GPU preference in the Windows registry."));
        m_isUpdating = true;
        const int oldIdx = m_pGpuPreferenceCombo->findData(static_cast<int>(
            stored.value_or(GpuPreference::Mode::Automatic)));
        m_pGpuPreferenceCombo->setCurrentIndex(oldIdx >= 0 ? oldIdx : 0);
        m_isUpdating = false;
        return;
    }

    BasicLogger::logInfo(std::string("SettingsPanel: GPU preference -> ") +
                         GpuPreference::modeToString(mode) +
                         ", restarting now");

    restartProgram();  // immediately (decision S61)
}

void SettingsPanel::onLanguageChanged(int index)
{
    namespace language = lumi::core::language;
    auto* combo = qobject_cast<QComboBox*>(sender());
    if (combo == nullptr || index < 0) return;
    const language::Language chosen = language::fromCode(combo->itemData(index).toString());
    if (chosen == language::stored()) return;
    language::store(chosen);
    if (chosen == language::current()) return;  // back to what is shown: nothing to restart for

    QMessageBox question(QMessageBox::Question, tr("Language"),
                         tr("The language changes with the next start of LumiViz.\n\nRestart now?"),
                         QMessageBox::NoButton, this);
    question.setObjectName(QStringLiteral("languageRestart"));
    QPushButton* restart = question.addButton(tr("Restart now"), QMessageBox::AcceptRole);
    question.addButton(tr("Later"), QMessageBox::RejectRole);
    question.setDefaultButton(restart);
    (void)lumi::ui::executeDialog(question);
    if (question.clickedButton() == restart) restartProgram();
}

void SettingsPanel::onTargetFpsChanged(int value)
{
    if (m_isUpdating)
    {
        return;
    }
    
    // TODO: Publish target FPS change event
    BasicLogger::logDebug("SettingsPanel: Target FPS changed to: " + 
                          std::to_string(value));
}

void SettingsPanel::onVSyncChanged(bool checked)
{
    if (m_isUpdating)
    {
        return;
    }
    
    // VSync checkbox changes frame mode
    if (checked)
    {
        m_pFrameModeCombo->setCurrentIndex(2);  // VSync mode
    }
    else if (m_pFrameModeCombo->currentIndex() == 2)
    {
        m_pFrameModeCombo->setCurrentIndex(0);  // Back to Limited
    }
    
    BasicLogger::logDebug("SettingsPanel: VSync " + 
                          std::string(checked ? "enabled" : "disabled"));
}

void SettingsPanel::onResetImportBrowserDir()
{
    // The Import Browser owns its setting — it clears the stored path and
    // navigates home (permanent subscription, works while hidden).
    if (auto* eventBus = services().tryResolve<IEventBus>())
    {
        eventBus->publish(ResetImportBrowserDirEvent{});
        BasicLogger::logInfo("SettingsPanel: Import Browser start folder reset requested");
    }
}

void SettingsPanel::fillSearchFolders(int select)
{
    if (m_pSearchDirList == nullptr) return;
    const QStringList folder = lumi::core::searchfolders::list();
    {
        const QSignalBlocker rest(m_pSearchDirList);
        m_pSearchDirList->clear();
        for (const QString& single : folder)
        {
            auto* entry = new QListWidgetItem(QDir::toNativeSeparators(single), m_pSearchDirList);
            // a folder that does not exist right now (a drive is missing) stays — and says so
            if (!QFileInfo(single).isDir())
            {
                entry->setText(tr("%1  (not found)").arg(QDir::toNativeSeparators(single)));
                entry->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            }
            entry->setData(Qt::UserRole, single);
        }
        if (select >= 0 && select < m_pSearchDirList->count()) m_pSearchDirList->setCurrentRow(select);
    }
    const int row = m_pSearchDirList->currentRow();
    m_pSearchDirRemoveButton->setEnabled(row >= 0);
    m_pSearchDirUpButton->setEnabled(row > 0);
    m_pSearchDirDownButton->setEnabled(row >= 0 && row < m_pSearchDirList->count() - 1);
}

void SettingsPanel::onAddSearchDir()
{
    QStringList folder = lumi::core::searchfolders::list();
    const QString start = folder.isEmpty() ? QDir::homePath() : folder.last();
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Add search folder"), start);
    if (dir.isEmpty()) return;  // cancelled — the list stays
    folder << dir;
    lumi::core::searchfolders::setList(folder);
    const QStringList fresh = lumi::core::searchfolders::list();
    fillSearchFolders(static_cast<int>(fresh.indexOf(QDir::cleanPath(dir), 0, Qt::CaseInsensitive)));
    BasicLogger::logInfo("SettingsPanel: search folder added (" + dir.toStdString() + "), " +
                         std::to_string(fresh.size()) + " in the list");
}

void SettingsPanel::onRemoveSearchDir()
{
    const int row = m_pSearchDirList->currentRow();
    QStringList folder = lumi::core::searchfolders::list();
    if (row < 0 || row >= folder.size()) return;
    const QString path = folder.takeAt(row);
    lumi::core::searchfolders::setList(folder);
    fillSearchFolders(std::min(row, static_cast<int>(folder.size()) - 1));
    BasicLogger::logInfo("SettingsPanel: search folder removed (" + path.toStdString() + ")");
}

void SettingsPanel::onMoveSearchDir(int direction)
{
    const int row = m_pSearchDirList->currentRow();
    QStringList folder = lumi::core::searchfolders::list();
    const int target = row + direction;
    if (row < 0 || row >= folder.size() || target < 0 || target >= folder.size()) return;
    folder.swapItemsAt(row, target);
    lumi::core::searchfolders::setList(folder);
    fillSearchFolders(target);
}

void SettingsPanel::onOpenAppDataDir()
{
    const QString path =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty())
    {
        QMessageBox::warning(this, tr("User Data"),
                             tr("Qt reports no writable data location."));
        return;
    }
    // Create before opening: on the first start the folder does not exist
    // yet, and the file manager then silently opens nothing.
    QDir().mkpath(path);
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
    {
        QMessageBox::warning(this, tr("User Data"),
                             tr("Could not open the folder:\n%1").arg(path));
        return;
    }
    BasicLogger::logInfo("SettingsPanel: user data folder opened (" +
                         path.toStdString() + ")");
}

// =============================================================================
// UI Setup
// =============================================================================

void SettingsPanel::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    m_pTabWidget = new QTabWidget(this);
    m_pTabWidget->addTab(createAudioTab(), tr("Audio"));
    m_pTabWidget->addTab(createPerformanceTab(), tr("Performance"));
    m_pTabWidget->addTab(createPanelsTab(), tr("Panels"));
    m_pTabWidget->addTab(createEditorTab(), tr("Editor"));
    m_pTabWidget->addTab(createCameraTab(), tr("Camera"));
    m_pTabWidget->addTab(createHotkeyTab(), tr("Hotkeys"));
    m_pTabWidget->addTab(createLanguageTab(), tr("Language"));

    mainLayout->addWidget(m_pTabWidget);
}

QWidget* SettingsPanel::createAudioTab()
{
    auto* widget = new QWidget(this);
    auto* layout = new QFormLayout(widget);
    layout->setSpacing(8);

    // Audio Device
    m_pAudioDeviceCombo = new QComboBox(widget);
    m_pAudioDeviceCombo->setToolTip(tr("Select audio output device"));
    layout->addRow(tr("Device:"), m_pAudioDeviceCombo);

    // Buffer Size
    m_pBufferSizeSpinBox = new QSpinBox(widget);
    m_pBufferSizeSpinBox->setRange(256, 8192);
    m_pBufferSizeSpinBox->setSingleStep(256);
    m_pBufferSizeSpinBox->setValue(1024);
    m_pBufferSizeSpinBox->setSuffix(tr(" samples"));
    m_pBufferSizeSpinBox->setToolTip(tr("Lower = less latency, higher = more stable"));
    layout->addRow(tr("Buffer Size:"), m_pBufferSizeSpinBox);

    // Sample Rate
    m_pSampleRateSpinBox = new QSpinBox(widget);
    m_pSampleRateSpinBox->setRange(22050, 192000);
    m_pSampleRateSpinBox->setSingleStep(1000);
    m_pSampleRateSpinBox->setValue(44100);
    m_pSampleRateSpinBox->setSuffix(tr(" Hz"));
    m_pSampleRateSpinBox->setToolTip(tr("Audio sample rate"));
    layout->addRow(tr("Sample Rate:"), m_pSampleRateSpinBox);

    // S88 (Patrik's request): "Resume playback" — the same switch is in the
    // player panel; both read and write `player/resumePlayback`.
    {
        auto* resume = new QCheckBox(tr("Enable"), widget);
        resume->setObjectName(QStringLiteral("resumePlayback"));
        resume->setChecked(lumi::audio::resumeOn());
        resume->setToolTip(
            tr("If LumiViz is closed while a track is playing, the next start continues "
               "that track at the same position. Closed while paused or stopped: it stays "
               "silent."));
        connect(resume, &QCheckBox::toggled, this,
                [](bool on) { lumi::audio::setResume(on); });
        // the switch in the player panel may have changed the value
        auto* clock = new QTimer(resume);
        clock->setInterval(1000);
        connect(clock, &QTimer::timeout, resume, [resume]() {
            const bool on = lumi::audio::resumeOn();
            if (resume->isChecked() != on)
            {
                const QSignalBlocker rest(resume);
                resume->setChecked(on);
            }
        });
        clock->start();
        layout->addRow(tr("Resume playback:"), resume);
    }

    // Lyrics (S86, Patrik's decisions 3a/4a): online search as opt-in and
    // the storage location of a find. Both take effect immediately (QSettings), they
    // are read at the next title change (audio/LyricsOnline).
    {
        auto* online = new QCheckBox(tr("Enable"), widget);
        online->setObjectName(QStringLiteral("lyricsOnlineSearch"));
        online->setChecked(
            QSettings().value(QStringLiteral("lyrics/onlineSearch"), false).toBool());
        online->setToolTip(
            tr("When no lyrics are found locally, ask lrclib.net. This sends artist, title, "
               "album and duration of the playing track to that service. Off: nothing "
               "leaves this computer."));
        connect(online, &QCheckBox::toggled, this, [](bool on) {
            QSettings().setValue(QStringLiteral("lyrics/onlineSearch"), on);
        });
        layout->addRow(tr("Search lyrics online:"), online);

        auto* store = new QComboBox(widget);
        store->setObjectName(QStringLiteral("lyricsSaveLocation"));
        store->addItems({tr("User folder"), tr("Next to the song")});
        store->setCurrentIndex(
            QSettings().value(QStringLiteral("lyrics/saveLocation"), 0).toInt() == 1 ? 1 : 0);
        store->setToolTip(
            tr("Where lyrics fetched online are saved. User folder: %1. Next to the song: "
               "same name as the song with .lrc or .txt — if that folder is not writable, "
               "the user folder is used.")
                .arg(QDir::toNativeSeparators(lumi::audio::lyricsFolder())));
        connect(store, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [](int index) {
                    QSettings().setValue(QStringLiteral("lyrics/saveLocation"), index);
                });
        layout->addRow(tr("Save fetched lyrics:"), store);

        // S87: entries discarded with "Wrong lyrics" — view them
        // and release them again
        auto* blockListButton = new QPushButton(tr("Show…"), widget);
        blockListButton->setObjectName(QStringLiteral("lyricsBlockedShow"));
        blockListButton->setToolTip(
            tr("Lyrics entries you marked as wrong. They are not fetched again; unblock an "
               "entry here to allow it again."));
        connect(blockListButton, &QPushButton::clicked, this,
                [this]() { showLyricsBlockList(this); });
        layout->addRow(tr("Blocked lyrics:"), blockListButton);

        // S88: titles for which the service had nothing are not requested again for a
        // while — this can be reset here
        auto* forgetButton = new QPushButton(tr("Ask again"), widget);
        forgetButton->setObjectName(QStringLiteral("lyricsNotFoundForget"));
        forgetButton->setToolTip(
            tr("Tracks without lyrics online are remembered and not asked again for %1 days "
               "(instrumental: %2 days). This forgets them, so the next playback asks again.")
                .arg(lumi::audio::kLyricsMemoDaysNotFound)
                .arg(lumi::audio::kLyricsMemoDaysInstrumental));
        connect(forgetButton, &QPushButton::clicked, this, [forgetButton]() {
            const int n = lumi::audio::forgetLyricsMisses();
            QToolTip::showText(forgetButton->mapToGlobal(QPoint(0, forgetButton->height())),
                               tr("%1 remembered track(s) forgotten.").arg(n), forgetButton);
        });
        layout->addRow(tr("Lyrics not found:"), forgetButton);

        /* Karaoke layer: switch, blend mode and strength have been in the karaoke panel since S89. */
    }

    layout->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

QWidget* SettingsPanel::createLanguageTab()
{
    namespace language = lumi::core::language;
    auto* widget = new QWidget(this);
    widget->setObjectName(QStringLiteral("settingsLanguagePage"));
    auto* layout = new QFormLayout(widget);
    auto* combo = new QComboBox(widget);
    combo->setObjectName(QStringLiteral("settingsLanguage"));
    // Each language under its own name: whoever cannot read the interface must find it.
    combo->addItem(QStringLiteral("Deutsch"), language::codeOf(language::Language::German));
    combo->addItem(QStringLiteral("English"), language::codeOf(language::Language::English));
    combo->setCurrentIndex(combo->findData(language::codeOf(language::stored())));
    combo->setToolTip(tr("Language of menus, windows and descriptions. Takes effect at the next start."));
    connect(combo, &QComboBox::currentIndexChanged, this, &SettingsPanel::onLanguageChanged);
    layout->addRow(tr("Language:"), combo);
    return widget;
}

QWidget* SettingsPanel::createPerformanceTab()
{
    auto* widget = new QWidget(this);
    auto* layout = new QFormLayout(widget);
    layout->setSpacing(8);

    // Frame Mode
    m_pFrameModeCombo = new QComboBox(widget);
    m_pFrameModeCombo->addItems({
        tr("Limited (60 FPS)"),
        tr("Unlimited"),
        tr("VSync")
    });
    m_pFrameModeCombo->setToolTip(tr("Frame rate limiting mode"));
    layout->addRow(tr("Frame Mode:"), m_pFrameModeCombo);

    // Target FPS
    m_pTargetFpsSpinBox = new QSpinBox(widget);
    m_pTargetFpsSpinBox->setRange(15, 240);
    m_pTargetFpsSpinBox->setValue(60);
    m_pTargetFpsSpinBox->setSuffix(tr(" FPS"));
    m_pTargetFpsSpinBox->setToolTip(tr("Target frame rate (Limited mode only)"));
    layout->addRow(tr("Target FPS:"), m_pTargetFpsSpinBox);

    // VSync
    m_pVSyncCheckBox = new QCheckBox(tr("Enable"), widget);
    m_pVSyncCheckBox->setToolTip(tr("Synchronize with monitor refresh rate"));
    layout->addRow(tr("VSync:"), m_pVSyncCheckBox);

    // GPU preference: the Windows entry per application is the only control
    // (core/GpuPreference) and only takes effect at process start — that is why
    // a change triggers the restart IMMEDIATELY (decision S61).
    // The combo carries the numeric registry value as itemData, so that the
    // order of the entries stays free.
    m_pGpuPreferenceCombo = new QComboBox(widget);
    m_pGpuPreferenceCombo->addItem(
        tr("Automatic (Windows decides)"),
        static_cast<int>(GpuPreference::Mode::Automatic));
    m_pGpuPreferenceCombo->addItem(
        tr("High Performance"),
        static_cast<int>(GpuPreference::Mode::HighPerformance));
    m_pGpuPreferenceCombo->addItem(
        tr("Power Saving"),
        static_cast<int>(GpuPreference::Mode::PowerSaving));
    m_pGpuPreferenceCombo->setToolTip(
        tr("Which graphics card renders LumiViz. Stored per application in "
           "Windows; changing it RESTARTS LumiViz immediately."));
    {
        const auto stored = GpuPreference::readForExecutable(nativeExePath());
        const int mode = static_cast<int>(
            stored.value_or(GpuPreference::Mode::Automatic));
        const int idx = m_pGpuPreferenceCombo->findData(mode);
        m_pGpuPreferenceCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    layout->addRow(tr("Graphics Card:"), m_pGpuPreferenceCombo);

    // GPU actually used (GL_RENDERER) — the truth after the start,
    // not the setting. The tooltip lists all detected cards.
    m_pActiveGpuLabel = new QLabel(activeOpenGlRenderer(), widget);
    m_pActiveGpuLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    {
        QStringList lines;
        for (const auto& gpu : GpuInfo::enumerate())
        {
            lines << QStringLiteral("%1 — %2, %3 MB VRAM")
                         .arg(QString::fromStdString(gpu.name),
                              QString::fromStdString(gpu.typeString()))
                         .arg(gpu.vramMB());
        }
        m_pActiveGpuLabel->setToolTip(
            tr("Detected graphics cards:\n") + lines.join(QLatin1Char('\n')));
    }
    layout->addRow(tr("Active GPU:"), m_pActiveGpuLabel);

    layout->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

QWidget* SettingsPanel::createPanelsTab()
{
    auto* widget = new QWidget(this);
    auto* layout = new QFormLayout(widget);
    layout->setSpacing(8);

    // Effect Browser ("Import Browser" until S82): forget the persisted start
    // folder (back to the exe dir, where the bundled presets/ folder lives — S73)
    m_pResetImportDirButton = new QPushButton(tr("Reset Start Folder"), widget);
    m_pResetImportDirButton->setToolTip(
        tr("Forget the Effect Browser's saved folder and start in the "
           "application folder again — that is where the bundled presets/ "
           "folder lives"));
    layout->addRow(tr("Effect Browser:"), m_pResetImportDirButton);

    // AVS import: divisor of the automatically inserted Render Scale node.
    // Takes effect ONLY at the moment of import — afterwards the node in the preset
    // is the only truth (SSOT of the chain, decision S47).
    m_pAvsRenderScaleSpinBox = new QSpinBox(widget);
    m_pAvsRenderScaleSpinBox->setRange(1, 8);
    m_pAvsRenderScaleSpinBox->setPrefix(tr("window / "));
    m_pAvsRenderScaleSpinBox->setToolTip(
        tr("AVS imports get a Render Scale node with this divisor (1 = "
           "neutral). Classic Winamp presets use fixed pixel sizes — 2 or 4 "
           "restores the original fullscreen look."));
    {
        QSettings settings;
        m_pAvsRenderScaleSpinBox->setValue(
            settings.value(QStringLiteral("import/avsRenderScaleDivisor"), 1).toInt());
    }
    layout->addRow(tr("AVS Import Render Scale:"), m_pAvsRenderScaleSpinBox);

    // Movement table (S94): the app's default is building it spread over several
    // frames (no stall); "in one piece" is the behavior of the original and that of
    // the comparison runs. Takes effect immediately on every table created
    // from now on.
    {
        auto* table = new QComboBox(widget);
        table->addItem(tr("Spread over frames (no freeze)"));
        table->addItem(tr("At once (like original AVS)"));
        table->setCurrentIndex(
            QSettings().value(QLatin1String(MultiEffectVisualizer::kMovementSetting), false).toBool()
                ? 1
                : 0);
        table->setToolTip(
            tr("The Movement effect evaluates its script once per pixel and stores the result "
               "in a table — about half a second per Movement in Full HD.\n\n"
               "Spread over frames: the table is built a few milliseconds per frame; until it "
               "is ready the effect uses a coarse 96 x 72 grid, so the first second or two "
               "look slightly different. Scripts that read reg, megabuf, rand or audio see "
               "these values over several frames instead of one instant.\n\n"
               "At once: the picture stands still while the table is built, exactly like "
               "original AVS. Choose this to compare a preset with the original."));
        connect(table, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [](int index) {
            QSettings().setValue(QLatin1String(MultiEffectVisualizer::kMovementSetting),
                                 index == 1);
            MultiEffectVisualizer::setMovementSliceMs(
                index == 1 ? 0.0 : MultiEffectVisualizer::kMovementSliceAppMs);
        });
        layout->addRow(tr("Movement Table:"), table);
    }

    // Composer seam N9 (docs/ui/Composer_Konzept.md §12.2): what Open
    // Composition does and what happens at the end of a composition (S95).
    // Both are read by the Composer's session when the time comes.
    {
        using lumi::composer::AtEnd;
        using lumi::composer::Session;
        auto* openAfterImport = new QComboBox(widget);
        openAfterImport->setObjectName(QStringLiteral("composerOpenBehaviour"));
        openAfterImport->addItem(tr("Starts playing"));
        openAfterImport->addItem(tr("Holds at the start"));
        openAfterImport->setCurrentIndex(Session::openHolds() ? 1 : 0);
        openAfterImport->setToolTip(
            tr("What File → Open Composition... does after loading.\n\n"
               "Starts playing: the Composer is switched on and the composition runs at once.\n\n"
               "Holds at the start: the Composer is switched on and waits at position zero — "
               "press Play in the Composer panel."));
        connect(openAfterImport, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [](int index) { Session::setOpenHolds(index == 1); });
        layout->addRow(tr("Open Composition:"), openAfterImport);

        auto* end = new QComboBox(widget);
        end->setObjectName(QStringLiteral("composerAtEnd"));
        end->addItem(tr("Hold at the end"));
        end->addItem(tr("Return to the start"));
        end->addItem(tr("Switch the Composer off"));
        end->setCurrentIndex(static_cast<int>(Session::atEnd()));
        end->setToolTip(
            tr("What happens when a composition reaches its end and Loop is off.\n\n"
               "Hold at the end: the picture stays black, the karaoke layer keeps running, "
               "the Composer stays on. Play starts again from the beginning.\n\n"
               "Return to the start: jumps to position zero and waits there, like Stop.\n\n"
               "Switch the Composer off: the effect chain delivers the picture again; the "
               "composition stays loaded in the Composer panel."));
        connect(end, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [](int index) { Session::setAtEnd(static_cast<AtEnd>(index)); });
        layout->addRow(tr("End of a Composition:"), end);

        // Change between player and Composer (Patrik's request, S98)
        auto* playerResumes = new QCheckBox(tr("Player resumes when the Composer hands the audio back"), widget);
        playerResumes->setObjectName(QStringLiteral("composerPlayerResumes"));
        playerResumes->setChecked(Session::playerResumesPlaying());
        playerResumes->setToolTip(
            tr("A composition with an audio channel pauses the player while it plays.\n\n"
               "On: if the player was playing when the Composer took over, it continues by "
               "itself when the Composer is switched off (or its last audio channel is disabled).\n\n"
               "Off: the player stays paused — press Play to continue."));
        connect(playerResumes, &QCheckBox::toggled, this,
                [](bool on) { Session::setPlayerResumesPlaying(on); });
        layout->addRow(tr("Composer off:"), playerResumes);

        auto* continueAfterOn = new QCheckBox(tr("Composition continues when the Composer is switched on again"), widget);
        continueAfterOn->setObjectName(QStringLiteral("composerResumesWhenSwitchedOn"));
        continueAfterOn->setChecked(Session::resumesWhenSwitchedOn());
        continueAfterOn->setToolTip(
            tr("On: if the composition was playing when the Composer was switched off, it "
               "continues by itself when the Composer is switched on again.\n\n"
               "Off: Composer on waits at the remembered position — press Play to continue.\n\n"
               "A newly loaded composition follows \"Open Composition\" above."));
        connect(continueAfterOn, &QCheckBox::toggled, this,
                [](bool on) { Session::setResumesWhenSwitchedOn(on); });
        layout->addRow(tr("Composer on:"), continueAfterOn);

        // Length of an image clip dragged in (Patrik's request, S98)
        auto* clipLength = new QSpinBox(widget);
        clipLength->setObjectName(QStringLiteral("composerNewClipSeconds"));
        clipLength->setRange(1, 600);
        clipLength->setSuffix(tr(" s"));
        clipLength->setValue(static_cast<int>(Session::newClipMs() / 1000));
        clipLength->setToolTip(
            tr("How long a preset becomes when it is dragged into a composition.\n\n"
               "In a gap it still ends at the next clip. Songs keep their own length."));
        connect(clipLength, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [](int seconds) { Session::setNewClipSeconds(seconds); });
        layout->addRow(tr("New clip length:"), clipLength);

        // Timeline following the playhead (S102, Patrik's decision ZO6)
        auto* followPlayhead = new QComboBox(widget);
        followPlayhead->setObjectName(QStringLiteral("composerScrollWithPlayheadMode"));
        followPlayhead->addItem(tr("Smooth"));
        followPlayhead->addItem(tr("By page"));
        followPlayhead->setCurrentIndex(Session::followPlayheadPageWise() ? 1 : 0);
        followPlayhead->setToolTip(
            tr("How the Composer timeline follows the playhead while a composition plays and the "
               "time is zoomed in (switch \"Scroll with playhead\" in the Composer panel).\n\n"
               "Smooth: the playhead stays in the middle and the clips move under it.\n\n"
               "By page: the view stands still until the playhead leaves it, then turns one page."));
        connect(followPlayhead, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [](int index) { Session::setFollowPlayheadPageWise(index == 1); });
        layout->addRow(tr("Scroll with playhead:"), followPlayhead);

        // Visual test controller (S105, Patrik's decision L1: a with setting, default off).
        // Only if the controller lies next to the exe: the release package lacks the
        // tester, so the check box would have no effect there (Patrik's decision, S105).
        if (lumi::sichttest::present())
        {
            auto* sichttestPlays = new QCheckBox(tr("A loaded template starts playing"), widget);
            sichttestPlays->setObjectName(QStringLiteral("composerSichttestPlaysAfterLoad"));
            sichttestPlays->setChecked(Session::sichttestPlaysAfterLoad());
            sichttestPlays->setToolTip(
                tr("Only for LumiViz started with --testing, when the tester Sichttest loads a "
                   "composition for a test section.\n\n"
                   "Off: the composition is loaded and waits — Composer off, position zero, nothing "
                   "plays. Every test section starts from the same state.\n\n"
                   "On: after loading, the Composer is switched on and the composition plays at once."));
            connect(sichttestPlays, &QCheckBox::toggled, this,
                    [](bool on) { Session::setSichttestPlaysAfterLoad(on); });
            layout->addRow(tr("Sichttest:"), sichttestPlays);
        }
    }

    // MilkDrop buffer change (S66): app default for Milkdrop nodes whose
    // own switch is set to "App setting". Keep = original semantics
    // (each preset inherits the image of its predecessor).
    m_pMilkBufferChangeCombo = new QComboBox(widget);
    m_pMilkBufferChangeCombo->addItem(tr("Keep image (original)"),
                                       QStringLiteral("behalten"));
    m_pMilkBufferChangeCombo->addItem(tr("Clear (fresh start)"),
                                       QStringLiteral("loeschen"));
    m_pMilkBufferChangeCombo->addItem(tr("Fade (one-time mix, see %)"),
                                       QStringLiteral("fading"));
    m_pMilkBufferChangeCombo->addItem(tr("Fade out (over time, see s)"),
                                       QStringLiteral("ausblenden"));
    m_pMilkBufferChangeCombo->setToolTip(
        tr("What happens to the inherited feedback image when a MilkDrop "
           "preset is replaced by another one. Keep = original MilkDrop "
           "behavior (presets inherit the predecessor's image). Clear = "
           "fresh deterministic start like after app launch. Fade = mix of "
           "inherited image and fresh seed. Nodes can override this per "
           "node in the Effect Chain editor."));
    {
        QSettings settings;
        const QString stored =
            settings.value(QStringLiteral("milkdrop/bufferChange"),
                           QStringLiteral("behalten"))
                .toString();
        const int idx = m_pMilkBufferChangeCombo->findData(stored);
        m_pMilkBufferChangeCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    layout->addRow(tr("MilkDrop Preset Switch:"), m_pMilkBufferChangeCombo);

    m_pMilkBufferFadingSpinBox = new QSpinBox(widget);
    m_pMilkBufferFadingSpinBox->setRange(0, 100);
    m_pMilkBufferFadingSpinBox->setSuffix(tr(" %"));
    m_pMilkBufferFadingSpinBox->setToolTip(
        tr("Fade mode only: how much of the inherited image survives "
           "(0 % = like Clear, 100 % = like Keep)."));
    {
        QSettings settings;
        m_pMilkBufferFadingSpinBox->setValue(
            settings.value(QStringLiteral("milkdrop/bufferFadingPercent"), 50)
                .toInt());
    }
    m_pMilkBufferFadingSpinBox->setEnabled(
        m_pMilkBufferChangeCombo->currentData().toString() ==
        QLatin1String("fading"));
    layout->addRow(tr("MilkDrop Fade Amount:"), m_pMilkBufferFadingSpinBox);

    m_pMilkBufferFadeOutSpinBox = new QDoubleSpinBox(widget);
    m_pMilkBufferFadeOutSpinBox->setRange(0.1, 60.0);
    m_pMilkBufferFadeOutSpinBox->setSingleStep(0.5);
    m_pMilkBufferFadeOutSpinBox->setSuffix(tr(" s"));
    m_pMilkBufferFadeOutSpinBox->setToolTip(
        tr("Fade-out mode only: how long until the inherited image has "
           "completely died away (fresh drawing of the new preset stays)."));
    {
        QSettings settings;
        m_pMilkBufferFadeOutSpinBox->setValue(
            settings.value(QStringLiteral("milkdrop/bufferFadeSec"), 2.0)
                .toDouble());
    }
    m_pMilkBufferFadeOutSpinBox->setEnabled(
        m_pMilkBufferChangeCombo->currentData().toString() ==
        QLatin1String("ausblenden"));
    layout->addRow(tr("MilkDrop Fade-out Time:"), m_pMilkBufferFadeOutSpinBox);

    // View fade (S67): hides the noise seed (cold start/clear) behind a
    // short fade-in from black — purely cosmetic, dynamics untouched.
    m_pMilkViewFadeCheckBox = new QCheckBox(tr("Enable"), widget);
    m_pMilkViewFadeCheckBox->setToolTip(
        tr("Briefly fades in from black (~0.5 s) whenever a MilkDrop buffer "
           "starts from the fresh noise seed (app start, resize, Clear "
           "switch) — hides the visible noise. Purely cosmetic: the preset "
           "dynamics and the seed energy are unaffected. Takes effect the "
           "next time a preset or chain is loaded."));
    {
        QSettings settings;
        m_pMilkViewFadeCheckBox->setChecked(
            settings.value(QStringLiteral("milkdrop/viewBlend"), true).toBool());
    }
    layout->addRow(tr("MilkDrop Start Fade-in:"), m_pMilkViewFadeCheckBox);

    // Image search folders (requirement S50, implemented S53): AVS stores its images in
    // the AVS root directory, but the presets in subfolders. The import already searches
    // three levels upward — this folder is the last resort if the images are somewhere
    // else entirely.
    // Since S116 (Patrik's request) a list, and it also applies to MilkDrop:
    // textures and sprites that do not lie next to the preset (core/SearchFolders.hpp).
    {
        auto* field = new QWidget(widget);
        auto* column = new QVBoxLayout(field);
        column->setContentsMargins(0, 0, 0, 0);
        m_pSearchDirList = new QListWidget(field);
        m_pSearchDirList->setObjectName(QStringLiteral("settingsSearchDirs"));
        m_pSearchDirList->setMaximumHeight(m_pSearchDirList->fontMetrics().lineSpacing() * 5 + 8);
        m_pSearchDirList->setToolTip(
            tr("Folders searched for the images of AVS presets (Texer, Picture, AVI) and for the textures "
               "and sprites of MilkDrop presets, when they are not found next to the preset or in the "
               "folders above it. Searched from top to bottom; in each folder also in \"textures\" and "
               "\"sprites\" for MilkDrop. Takes effect the next time a preset is loaded. The first folder "
               "is also where the image chooser of the Effect Chain editor starts."));
        column->addWidget(m_pSearchDirList);
        auto* series = new QHBoxLayout;
        m_pSearchDirAddButton = new QPushButton(tr("Add..."), field);
        m_pSearchDirAddButton->setObjectName(QStringLiteral("settingsSearchDirAdd"));
        m_pSearchDirRemoveButton = new QPushButton(tr("Remove"), field);
        m_pSearchDirRemoveButton->setObjectName(QStringLiteral("settingsSearchDirRemove"));
        m_pSearchDirUpButton = new QPushButton(QStringLiteral("▲"), field);
        m_pSearchDirUpButton->setObjectName(QStringLiteral("settingsSearchDirUp"));
        m_pSearchDirUpButton->setToolTip(tr("Search this folder earlier"));
        m_pSearchDirUpButton->setFixedWidth(30);
        m_pSearchDirDownButton = new QPushButton(QStringLiteral("▼"), field);
        m_pSearchDirDownButton->setObjectName(QStringLiteral("settingsSearchDirDown"));
        m_pSearchDirDownButton->setToolTip(tr("Search this folder later"));
        m_pSearchDirDownButton->setFixedWidth(30);
        series->addWidget(m_pSearchDirAddButton);
        series->addWidget(m_pSearchDirRemoveButton);
        series->addWidget(m_pSearchDirUpButton);
        series->addWidget(m_pSearchDirDownButton);
        series->addStretch(1);
        column->addLayout(series);
        fillSearchFolders();
        layout->addRow(tr("Image and Texture Search Folders:"), field);
    }

    // Open the user data folder in the file manager. The user's own node presets
    // end up there (`nodepresets/<typkey>/`, S53) — without this button
    // one would have to guess the path.
    m_pOpenAppDataButton = new QPushButton(tr("Open Folder"), widget);
    m_pOpenAppDataButton->setToolTip(
        tr("Open the folder holding your own data (node presets, …) in the file "
           "manager. It is created if it does not exist yet."));
    // Export and import of the user's own data (Datenablage_Konzept.md §4a, S114):
    // the three buttons are in one row.
    m_pExportDataButton = new QPushButton(tr("Export..."), widget);
    m_pExportDataButton->setObjectName(QStringLiteral("userDataExport"));
    m_pExportDataButton->setToolTip(
        tr("Write your own presets, templates, trails and fades — all or some — into one file "
           "(.lvdata) to keep or to carry to another computer."));
    m_pImportDataButton = new QPushButton(tr("Import..."), widget);
    m_pImportDataButton->setObjectName(QStringLiteral("userDataImport"));
    m_pImportDataButton->setToolTip(
        tr("Read a .lvdata file. You choose what to take and what happens when a name already exists."));
    auto* userDataRow = new QWidget(widget);
    auto* userDataLayout = new QHBoxLayout(userDataRow);
    userDataLayout->setContentsMargins(0, 0, 0, 0);
    userDataLayout->addWidget(m_pOpenAppDataButton);
    userDataLayout->addWidget(m_pExportDataButton);
    userDataLayout->addWidget(m_pImportDataButton);
    userDataLayout->addStretch(1);
    layout->addRow(tr("User Data:"), userDataRow);

    // Loop, stage 11a (decision S2 a, Patrik S115): what happens to a sound file
    // selected in the Instrument Creator via "File...". The dialog there remembers
    // the choice with "Don't ask again" — here it can be changed and taken back.
    {
        auto* choice = new QComboBox(widget);
        choice->setObjectName(QStringLiteral("sampleCopyChoice"));
        choice->addItem(tr("Ask each time"), static_cast<int>(lumi::loop::SampleCopy::Ask));
        choice->addItem(tr("Copy to My samples"), static_cast<int>(lumi::loop::SampleCopy::Copy));
        choice->addItem(tr("Use it where it is"), static_cast<int>(lumi::loop::SampleCopy::InPlace));
        choice->setCurrentIndex(choice->findData(static_cast<int>(lumi::loop::sampleCopyChoice())));
        choice->setToolTip(
            tr("What happens to a sound file chosen with File... in the Instrument Creator. A copy "
               "in My samples goes along with an export and stays when the original moves; without "
               "a copy the instrument names the file where it lies."));
        connect(choice, QOverload<int>::of(&QComboBox::activated), widget, [choice](int index) {
            lumi::loop::setSampleCopyChoice(static_cast<lumi::loop::SampleCopy>(choice->itemData(index).toInt()));
        });
        layout->addRow(tr("Chosen Sample Files:"), choice);
    }

    // Loop, stage 29f (H3 a, TS1 a): the limit of the tone cache, what it currently holds,
    // and Clear. A smaller limit applies immediately; typed input is only applied with Enter or
    // on leaving the field, otherwise a half-typed number would discard tones.
    {
        auto* row = new QWidget(widget);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto* limit = new QDoubleSpinBox(row);
        limit->setObjectName(QStringLiteral("loopSoundMemoryLimit"));
        limit->setRange(lumi::loop::kToneCacheMinMb / 1024.0, lumi::loop::kToneCacheMaxMb / 1024.0);
        limit->setSingleStep(0.25);
        limit->setDecimals(2);
        limit->setSuffix(tr(" GB"));
        limit->setKeyboardTracking(false);
        limit->setValue(lumi::loop::rememberedToneCacheLimitMb() / 1024.0);
        const QString tip =
            tr("Sounds the Loop has computed or decoded are kept in memory, so opening a loop or composition again "
               "starts at once. When the limit is reached, the sounds not used for the longest time go. Clear "
               "forgets all of them; they are computed again when needed. Nothing is kept after a restart.");
        limit->setToolTip(tip);
        connect(limit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), row, [](double gb) {
            lumi::loop::rememberToneCacheLimitMb(static_cast<int>(std::lround(gb * 1024.0)));
        });

        auto* occupied = new QLabel(row);
        occupied->setObjectName(QStringLiteral("loopSoundMemoryInUse"));
        occupied->setToolTip(tip);
        const auto showStatus = [occupied]() {
            const lumi::loop::ToneCacheStatus status = lumi::loop::toneCache().status();
            const double mb = static_cast<double>(status.bytes) / (1024.0 * 1024.0);
            const QString amount = mb >= 1024.0 ? tr("%1 GB").arg(mb / 1024.0, 0, 'f', 2)
                                               : tr("%1 MB").arg(static_cast<qint64>(std::llround(mb)));
            const QString tones = status.tones == 1 ? tr("1 sound") : tr("%1 sounds").arg(status.tones);
            const QString text = tr("in use: %1 · %2").arg(amount, tones);
            if (occupied->text() != text) occupied->setText(text);
        };
        showStatus();
        auto* clock = new QTimer(occupied);
        clock->setInterval(1000);
        connect(clock, &QTimer::timeout, occupied, showStatus);
        clock->start();

        auto* clearAction = new QPushButton(tr("Clear"), row);
        clearAction->setObjectName(QStringLiteral("loopSoundMemoryClear"));
        clearAction->setToolTip(tr("Forget all kept sounds. A loop that is playing keeps the sounds it holds; everything "
                              "else is computed again when needed."));
        connect(clearAction, &QPushButton::clicked, occupied, [showStatus]() {
            lumi::loop::toneCache().clear();
            showStatus();
        });

        rowLayout->addWidget(limit);
        rowLayout->addWidget(occupied);
        rowLayout->addWidget(clearAction);
        rowLayout->addStretch(1);
        layout->addRow(tr("Loop Sound Memory:"), row);
    }

    // Loop, stage 30e (F5 a, FZ3 a): the frozen clips on disk — built like the row
    // above; Clear asks for confirmation because the files are removed from the disk
    {
        auto* row = new QWidget(widget);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto* limit = new QDoubleSpinBox(row);
        limit->setObjectName(QStringLiteral("loopFrozenLimit"));
        limit->setRange(lumi::loop::kFrozenMinMb / 1024.0, lumi::loop::kFrozenMaxMb / 1024.0);
        limit->setSingleStep(0.25);
        limit->setDecimals(2);
        limit->setSuffix(tr(" GB"));
        limit->setKeyboardTracking(false);
        limit->setValue(lumi::loop::rememberedFrozenLimitMb() / 1024.0);
        const QString tip =
            tr("Frozen clips play a computed waveform instead of computing their sounds. The files lie in "
               "your user folder (%1) and can be computed again at any time — they are not part of Export... "
               "of your data. When the limit is reached, the clips not played for the longest time go.")
                .arg(QDir::toNativeSeparators(lumi::loop::frozenFolder()));
        limit->setToolTip(tip);
        connect(limit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), row, [](double gb) {
            lumi::loop::rememberFrozenLimitMb(static_cast<int>(std::lround(gb * 1024.0)));
        });

        auto* occupied = new QLabel(row);
        occupied->setObjectName(QStringLiteral("loopFrozenOnDisk"));
        occupied->setToolTip(tip);
        const auto showStatus = [occupied]() {
            const lumi::loop::FrozenStatus status = lumi::loop::frozenStatus();
            const double mb = static_cast<double>(status.bytes) / (1024.0 * 1024.0);
            const QString amount = mb >= 1024.0 ? tr("%1 GB").arg(mb / 1024.0, 0, 'f', 2)
                                               : tr("%1 MB").arg(static_cast<qint64>(std::llround(mb)));
            const QString clips = status.files == 1 ? tr("1 clip") : tr("%1 clips").arg(status.files);
            const QString text = tr("on disk: %1 · %2").arg(amount, clips);
            if (occupied->text() != text) occupied->setText(text);
        };
        showStatus();
        auto* clock = new QTimer(occupied);
        clock->setInterval(1000);
        connect(clock, &QTimer::timeout, occupied, showStatus);
        clock->start();

        auto* clearAction = new QPushButton(tr("Clear frozen clips"), row);
        clearAction->setObjectName(QStringLiteral("loopFrozenClear"));
        clearAction->setToolTip(tr("Delete all frozen waveforms. Frozen clips then compute their sounds again when they play."));
        connect(clearAction, &QPushButton::clicked, occupied, [this, showStatus]() {
            QMessageBox prompt(QMessageBox::Question, tr("Clear frozen clips"),
                              tr("Delete all frozen waveforms from the disk? Frozen clips stay frozen and are "
                                 "computed again when they play."),
                              QMessageBox::Yes | QMessageBox::Cancel, this);
            prompt.setObjectName(QStringLiteral("loopFrozenClearQuestion"));
            prompt.setDefaultButton(QMessageBox::Cancel);
            if (lumi::ui::executeDialog(prompt) != QMessageBox::Yes) return;
            (void)lumi::loop::clearFrozen();
            showStatus();
        });

        rowLayout->addWidget(limit);
        rowLayout->addWidget(occupied);
        rowLayout->addWidget(clearAction);
        rowLayout->addStretch(1);
        layout->addRow(tr("Frozen Clips:"), row);
    }

    // Loop, stage 30h (F4 a, FZ5 a D, FZ7 a): from which compute time on a clip carries the hourglass —
    // and whether it shows the work or the waiting time; the threshold applies to the selected number
    {
        auto* row = new QWidget(widget);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        const QString tip = tr("A clip whose sounds take longer to compute shows an hourglass with the time — "
                                "Freeze clip to start it at once. Computing work: all its sounds one after another "
                                "on one core. Waiting time: divided by the threads that compute.");
        auto* from = new QLabel(tr("from"), row);
        auto* threshold = new QDoubleSpinBox(row);
        threshold->setObjectName(QStringLiteral("loopFreezeHint"));
        threshold->setRange(lumi::loop::kFreezeHintMinS, lumi::loop::kFreezeHintMaxS);
        threshold->setSingleStep(0.1);
        threshold->setDecimals(1);
        threshold->setSuffix(tr(" s"));
        threshold->setKeyboardTracking(false);
        threshold->setValue(lumi::loop::rememberedFreezeHintS());
        threshold->setToolTip(tip);
        connect(threshold, QOverload<double>::of(&QDoubleSpinBox::valueChanged), row,
                [](double s) { lumi::loop::rememberFreezeHintS(s); });
        auto* of = new QLabel(tr("of"), row);
        auto* kind = new QComboBox(row);
        kind->setObjectName(QStringLiteral("loopFreezeHintKind"));
        kind->addItem(tr("computing work"));
        kind->addItem(tr("waiting time"));
        kind->setCurrentIndex(lumi::loop::rememberedFreezeHintKind() == lumi::loop::FreezeHintKind::Waiting ? 1 : 0);
        kind->setToolTip(tip);
        connect(kind, QOverload<int>::of(&QComboBox::currentIndexChanged), row, [](int i) {
            lumi::loop::rememberFreezeHintKind(i == 1 ? lumi::loop::FreezeHintKind::Waiting
                                                     : lumi::loop::FreezeHintKind::Work);
        });
        rowLayout->addWidget(from);
        rowLayout->addWidget(threshold);
        rowLayout->addWidget(of);
        rowLayout->addWidget(kind);
        rowLayout->addStretch(1);
        layout->addRow(tr("Freeze hint:"), row);
    }

    // Bundled data from the project folder instead of from the copy next to the exe
    // (Datenablage_Konzept.md, D9 a with switch; Patrik S114). The row exists only
    // in the development tree: next to an exe that was passed on there is no
    // project, both orders would read the same.
    if (lumi::core::bundled::projectPresent())
    {
        m_pBundledFromProjectCheckBox = new QCheckBox(tr("Read from the project folder first"), widget);
        m_pBundledFromProjectCheckBox->setObjectName(QStringLiteral("bundledFromProjectFirst"));
        m_pBundledFromProjectCheckBox->setToolTip(
            tr("Off (default): built-in presets, templates, instruments and icons are read from the "
               "copy next to the executable — what a shipped build reads; a file changed under "
               "asset/ needs a build first. On: they are read straight from the project folder. "
               "Takes effect after a restart."));
        m_pBundledFromProjectCheckBox->setChecked(lumi::core::bundled::projectFirst());
        layout->addRow(tr("Bundled Data:"), m_pBundledFromProjectCheckBox);
    }

    layout->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

QWidget* SettingsPanel::createHotkeyTab()
{
    auto* widget = new QWidget(this);
    auto* outer = new QVBoxLayout(widget);
    outer->setSpacing(8);

    auto* manager = services().tryResolve<ShortcutManager>();
    if (manager == nullptr)
    {
        outer->addWidget(new QLabel(tr("Hotkey layer not available."), widget));
        return widget;
    }

    m_pHotkeyStatusLabel = new QLabel(widget);
    m_pHotkeyStatusLabel->setWordWrap(true);

    // One group per category — the order follows the registry, so that
    // docs and UI show the same order (docs/ui/Hotkey_Konzept.md §4).
    auto* grid = new QGridLayout();
    grid->setColumnStretch(0, 1);
    int row = 0;
    auto lastCategory = std::optional<lumi::services::ShortcutCategory>{};

    for (const lumi::services::ShortcutAction& action : lumi::services::shortcutActions())
    {
        if (!lastCategory.has_value() || *lastCategory != action.category)
        {
            lastCategory = action.category;
            const QString title = QString::fromUtf8(
                lumi::services::shortcutCategoryLabel(action.category).data(),
                static_cast<int>(
                    lumi::services::shortcutCategoryLabel(action.category).size()));
            auto* header = new QLabel(QStringLiteral("— %1 —").arg(trTable(title)), widget);
            grid->addWidget(header, row++, 0, 1, 3);
        }

        const QString id = QString::fromUtf8(action.id.data(),
                                             static_cast<int>(action.id.size()));
        QString label = trTable(QString::fromUtf8(action.label.data(),
                                                  static_cast<int>(action.label.size())));
        if (!action.wired) label += tr("  (reserved, no function yet)");
        grid->addWidget(new QLabel(label, widget), row, 0);

        auto* edit = new QKeySequenceEdit(manager->sequenceFor(id), widget);
        edit->setMaximumSequenceLength(1);
        grid->addWidget(edit, row, 1);

        auto* reset = new QPushButton(tr("Default"), widget);
        reset->setToolTip(tr("Back to %1")
                              .arg(ShortcutManager::defaultSequenceFor(id).toString(
                                  QKeySequence::NativeText)));
        grid->addWidget(reset, row, 2);

        // Apply only once the recording is finished — otherwise every
        // intermediate step would be checked and rejected.
        connect(edit, &QKeySequenceEdit::editingFinished, this,
                [this, manager, id, edit]() {
                    const QString error = manager->setSequence(id, edit->keySequence());
                    if (error.isEmpty())
                    {
                        m_pHotkeyStatusLabel->setText(tr("Saved."));
                        return;
                    }
                    // Rejected: write back the old assignment, so that the
                    // field never shows something that does not apply.
                    edit->setKeySequence(manager->sequenceFor(id));
                    m_pHotkeyStatusLabel->setText(tr("Not assigned: %1").arg(error));
                });
        connect(reset, &QPushButton::clicked, this, [manager, id, edit]() {
            manager->resetToDefault(id);
            edit->setKeySequence(manager->sequenceFor(id));
        });
        ++row;
    }

    outer->addLayout(grid);

    auto* resetAll = new QPushButton(tr("All to defaults"), widget);
    connect(resetAll, &QPushButton::clicked, this, [this, manager, widget]() {
        manager->resetAllToDefaults();
        // Update all recording fields (order = registry order).
        const auto edits = widget->findChildren<QKeySequenceEdit*>();
        int i = 0;
        for (const lumi::services::ShortcutAction& a : lumi::services::shortcutActions())
        {
            if (i >= edits.size()) break;
            edits.at(i++)->setKeySequence(manager->sequenceFor(
                QString::fromUtf8(a.id.data(), static_cast<int>(a.id.size()))));
        }
        m_pHotkeyStatusLabel->setText(tr("All hotkeys reset to defaults."));
    });
    outer->addWidget(resetAll);
    outer->addWidget(m_pHotkeyStatusLabel);
    outer->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

QWidget* SettingsPanel::createEditorTab()
{
    // Beautify format of the script editors (Offene_Punkte §7, S69): common
    // block for ALL script types (AVS/Milkdrop EEL, LumiViz, GLSL/HLSL).
    // SSOT of the defaults is FormatOptions — the block is read by
    // EelScriptEditing::formatOptionsFromSettings() on the Beautify click.
    auto* widget = new QWidget();
    auto* layout = new QFormLayout(widget);

    const lumi::scripting::FormatOptions def;

    m_pEditorIndentSpinBox = new QSpinBox(widget);
    m_pEditorIndentSpinBox->setRange(0, 16);
    m_pEditorIndentSpinBox->setSuffix(tr(" spaces"));
    m_pEditorIndentSpinBox->setToolTip(
        tr("Beautify: spaces per indent level (EEL paren depth, GLSL/HLSL "
           "brace depth)."));
    m_pEditorOpSpacesCheckBox = new QCheckBox(tr("Enable"), widget);
    m_pEditorOpSpacesCheckBox->setToolTip(
        tr("Beautify (EEL only): single spaces around binary operators "
           "(x = 1 + 2). Off = compact (x=1+2). GLSL/HLSL lines keep their "
           "own spacing either way."));
    m_pEditorMaxBlankSpinBox = new QSpinBox(widget);
    m_pEditorMaxBlankSpinBox->setRange(0, 9);
    m_pEditorMaxBlankSpinBox->setToolTip(
        tr("Beautify: consecutive blank lines are clamped to this many."));
    {
        QSettings settings;
        m_pEditorIndentSpinBox->setValue(
            settings.value(QStringLiteral("editor/indentWidth"), def.indentWidth)
                .toInt());
        m_pEditorOpSpacesCheckBox->setChecked(
            settings
                .value(QStringLiteral("editor/spaceAroundOperators"),
                       def.spaceAroundOperators)
                .toBool());
        m_pEditorMaxBlankSpinBox->setValue(
            settings.value(QStringLiteral("editor/maxBlankLines"), def.maxBlankLines)
                .toInt());
    }
    layout->addRow(tr("Beautify Indent Width:"), m_pEditorIndentSpinBox);
    layout->addRow(tr("Spaces around Operators:"), m_pEditorOpSpacesCheckBox);
    layout->addRow(tr("Max. Blank Lines:"), m_pEditorMaxBlankSpinBox);

    auto* hint = new QLabel(
        tr("Applies to the Beautify button of the large script editors in the "
           "Effect Chain panel. Beautify only rewrites whitespace — tokens "
           "and comments survive unchanged."),
        widget);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#888"));
    layout->addRow(hint);

    layout->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

QWidget* SettingsPanel::createCameraTab()
{
    // Camera test recordings (S70, Patrik's idea): record short clips in the user's local folder.
    // Threefold benefit (Offene_Punkte §7): the Windows permission dialog appears on a deliberate click ·
    // the recording runs as a file via the VideoFrameCache in the frame step (deterministic, suitable for
    // probes) · with "Test recording" the videoSource node gets a third operating mode including a
    // fallback without a device.
    auto* widget = new QWidget();
    auto* layout = new QFormLayout(widget);

    m_pCamDeviceCombo = new QComboBox(widget);
    m_pCamDeviceCombo->setToolTip(
        tr("Camera device for the camera clip. Filling this list does not "
           "open a camera — that only happens when you click Record."));
    updateCamDevices();
    layout->addRow(tr("Camera:"), m_pCamDeviceCombo);

    auto* searchBtn = new QPushButton(tr("Rescan Devices"), widget);
    connect(searchBtn, &QPushButton::clicked, this,
            [this]() { updateCamDevices(); });
    layout->addRow(QString(), searchBtn);

    m_pCamDurationSpin = new QSpinBox(widget);
    m_pCamDurationSpin->setRange(2, 30);
    m_pCamDurationSpin->setSuffix(tr(" s"));
    m_pCamDurationSpin->setValue(
        QSettings().value(QStringLiteral("camera/recordingDuration"), 5).toInt());
    m_pCamDurationSpin->setToolTip(tr("Length of the camera clip in seconds."));
    layout->addRow(tr("Duration:"), m_pCamDurationSpin);

    m_pCamRecordingButton = new QPushButton(tr("● Record Camera Clip"), widget);
    m_pCamRecordingButton->setToolTip(
        tr("Starts the camera and records a clip into the per-user folder "
           "(Windows may ask for camera permission). The click also grants "
           "camera access to the Video Source nodes for this app session."));
    connect(m_pCamRecordingButton, &QPushButton::clicked, this,
            [this]() { startTestRecording(); });
    layout->addRow(m_pCamRecordingButton);

    m_pCamStatusLabel = new QLabel(widget);
    m_pCamStatusLabel->setWordWrap(true);
    layout->addRow(m_pCamStatusLabel);

    m_pCamList = new QListWidget(widget);
    m_pCamList->setFixedHeight(120);
    m_pCamList->setToolTip(
        tr("Existing camera clips — selectable in the Video Source node "
           "under Source 'Camera Clip'."));
    updateTestRecordingList();
    layout->addRow(tr("Camera clips:"), m_pCamList);

    auto* deleteBtn = new QPushButton(tr("Delete Selected Clip"), widget);
    connect(deleteBtn, &QPushButton::clicked, this, [this]() {
        auto* item = m_pCamList != nullptr ? m_pCamList->currentItem() : nullptr;
        if (item == nullptr) return;
        const QString file =
            lumi::services::LiveVideoFeed::testRecordingsFolder() +
            QStringLiteral("/") + item->text();
        if (QMessageBox::question(
                this, tr("Delete Camera Clip"),
                tr("Really delete '%1'?").arg(item->text())) !=
            QMessageBox::Yes)
            return;
        QFile::remove(file);
        updateTestRecordingList();
    });
    auto* folderBtn = new QPushButton(tr("Open Folder"), widget);
    folderBtn->setToolTip(tr("Opens the per-user camera clips folder "
                             "in the file manager."));
    connect(folderBtn, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(
            lumi::services::LiveVideoFeed::testRecordingsFolder()));
    });
    auto* buttonRow = new QWidget(widget);
    auto* buttonLayout = new QHBoxLayout(buttonRow);
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->addWidget(deleteBtn);
    buttonLayout->addWidget(folderBtn);
    layout->addRow(buttonRow);

    auto* hint = new QLabel(
        tr("Camera clips are stored per user (not in the project) and serve "
           "the Video Source node as a deterministic camera substitute — also "
           "as a fallback when no camera is connected."),
        widget);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#888"));
    layout->addRow(hint);

    layout->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));

    return widget;
}

void SettingsPanel::updateCamDevices()
{
    if (m_pCamDeviceCombo == nullptr) return;
    const QString previous = m_pCamDeviceCombo->currentData().toString();
    m_pCamDeviceCombo->clear();
    m_pCamDeviceCombo->addItem(tr("— none —"), QString());
    const auto devices = QMediaDevices::videoInputs();
    for (const QCameraDevice& d : devices)
    {
        m_pCamDeviceCombo->addItem(d.description(), QString::fromUtf8(d.id()));
        if (QString::fromUtf8(d.id()) == previous)
            m_pCamDeviceCombo->setCurrentIndex(m_pCamDeviceCombo->count() - 1);
    }
}

void SettingsPanel::updateTestRecordingList()
{
    if (m_pCamList == nullptr) return;
    m_pCamList->clear();
    const QDir folder(lumi::services::LiveVideoFeed::testRecordingsFolder());
    const auto entries = folder.entryList(QDir::Files, QDir::Name);
    for (const QString& name : entries) m_pCamList->addItem(name);
}

void SettingsPanel::startTestRecording()
{
    if (m_pCamRecorder != nullptr) return;  // a recording is already running
    const QString id = m_pCamDeviceCombo->currentData().toString();
    if (id.isEmpty())
    {
        m_pCamStatusLabel->setText(tr("⚠ Please select a camera first."));
        return;
    }
    QCameraDevice device;
    const auto devices = QMediaDevices::videoInputs();
    for (const QCameraDevice& d : devices)
    {
        if (QString::fromUtf8(d.id()) == id)
        {
            device = d;
            break;
        }
    }
    if (device.isNull())
    {
        m_pCamStatusLabel->setText(tr("⚠ Camera no longer available — "
                                      "rescan devices."));
        return;
    }

    // THE explicit user action (contract Offene_Punkte §7): from now on
    // the videoSource nodes may also start the camera in this app run.
    auto& feeds = lumi::services::LiveVideoFeed::instance();
    feeds.allowCamera();
    // This recording is a Qt Multimedia pipeline OF ITS OWN next to the service
    // — it must report itself, otherwise the emergency exit in
    // Application::shutdown does not work after a test recording (finding S71).
    feeds.rememberForeignFeed();

    const int seconds = m_pCamDurationSpin->value();
    QSettings().setValue(QStringLiteral("camera/recordingDuration"), seconds);
    // File name in English since S84 (decision 2a); existing `testaufnahme_*`
    // remain valid — the node remembers the file name, and the folder
    // (`testaufnahmen`) stays the same.
    const QString file =
        lumi::services::LiveVideoFeed::testRecordingsFolder() +
        QStringLiteral("/camera_clip_") +
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")) +
        QStringLiteral(".mp4");

    m_pCamera = new QCamera(device, this);
    m_pCamSession = new QMediaCaptureSession(this);
    m_pCamRecorder = new QMediaRecorder(this);
    m_pCamSession->setCamera(m_pCamera);
    m_pCamSession->setRecorder(m_pCamRecorder);
    m_pCamRecorder->setOutputLocation(QUrl::fromLocalFile(file));
    QMediaFormat format(QMediaFormat::MPEG4);
    format.setVideoCodec(QMediaFormat::VideoCodec::H264);
    m_pCamRecorder->setMediaFormat(format);
    connect(m_pCamRecorder, &QMediaRecorder::errorOccurred, this,
            [this](QMediaRecorder::Error, const QString& text) {
                m_pCamStatusLabel->setText(
                    tr("⚠ Recording failed: %1").arg(text));
                finishTestRecording();
            });
    connect(m_pCamRecorder, &QMediaRecorder::recorderStateChanged, this,
            [this](QMediaRecorder::RecorderState state) {
                if (state == QMediaRecorder::StoppedState)
                    finishTestRecording();
            });
    m_pCamera->start();
    m_pCamRecorder->record();
    m_pCamStatusLabel->setText(tr("● Recording (%1 s)…").arg(seconds));
    m_pCamRecordingButton->setEnabled(false);
    QTimer::singleShot(seconds * 1000, this, [this]() {
        if (m_pCamRecorder != nullptr) m_pCamRecorder->stop();
    });
}

void SettingsPanel::finishTestRecording(bool synced)
{
    if (m_pCamRecorder == nullptr) return;  // already cleaned up (error path)
    m_pCamRecorder->disconnect(this);  // against reentry from recorderStateChanged
    if (m_pCamRecorder->recorderState() != QMediaRecorder::StoppedState)
        m_pCamRecorder->stop();
    if (m_pCamera != nullptr) m_pCamera->stop();
    // First detach the session from its participants, so that the destruction
    // does not meet a half dismantled assembly in any order.
    if (m_pCamSession != nullptr)
    {
        m_pCamSession->setRecorder(nullptr);
        m_pCamSession->setCamera(nullptr);
    }
    if (synced)
    {
        // Shutdown: no event loop left for deleteLater (see header)
        delete m_pCamRecorder;
        delete m_pCamSession;
        delete m_pCamera;
    }
    else
    {
        m_pCamRecorder->deleteLater();
        if (m_pCamSession != nullptr) m_pCamSession->deleteLater();
        if (m_pCamera != nullptr) m_pCamera->deleteLater();
    }
    m_pCamRecorder = nullptr;
    m_pCamSession = nullptr;
    m_pCamera = nullptr;
    if (synced) return;  // do not touch the UI any more when quitting
    m_pCamRecordingButton->setEnabled(true);
    if (!m_pCamStatusLabel->text().startsWith(QStringLiteral("⚠")))
        m_pCamStatusLabel->setText(tr("✓ Camera clip saved."));
    updateTestRecordingList();
}

void SettingsPanel::setupConnections()
{
    // A running test recording is finished in an orderly way BEFORE the window/GL
    // teardown: otherwise camera/session/recorder die as QObject children in the
    // middle of ~MainWindow — the constellation that poisons the teardown
    // (finding S71). Synchronous, because there is no event loop here any more.
    if (auto* app = QCoreApplication::instance())
    {
        connect(app, &QCoreApplication::aboutToQuit, this,
                [this] { finishTestRecording(true); });
    }
    connect(m_pAudioDeviceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPanel::onAudioDeviceChanged);
    connect(m_pFrameModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPanel::onFrameModeChanged);
    connect(m_pGpuPreferenceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPanel::onGpuPreferenceChanged);
    connect(m_pTargetFpsSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &SettingsPanel::onTargetFpsChanged);
    connect(m_pVSyncCheckBox, &QCheckBox::toggled,
            this, &SettingsPanel::onVSyncChanged);
    connect(m_pResetImportDirButton, &QPushButton::clicked,
            this, &SettingsPanel::onResetImportBrowserDir);
    connect(m_pOpenAppDataButton, &QPushButton::clicked,
            this, &SettingsPanel::onOpenAppDataDir);
    connect(m_pSearchDirAddButton, &QPushButton::clicked, this, &SettingsPanel::onAddSearchDir);
    connect(m_pSearchDirRemoveButton, &QPushButton::clicked, this, &SettingsPanel::onRemoveSearchDir);
    connect(m_pSearchDirUpButton, &QPushButton::clicked, this, [this] { onMoveSearchDir(-1); });
    connect(m_pSearchDirDownButton, &QPushButton::clicked, this, [this] { onMoveSearchDir(1); });
    // a different row selected: only update the buttons (do not refill the list —
    // it is reporting itself right now)
    connect(m_pSearchDirList, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pSearchDirRemoveButton->setEnabled(row >= 0);
        m_pSearchDirUpButton->setEnabled(row > 0);
        m_pSearchDirDownButton->setEnabled(row >= 0 && row < m_pSearchDirList->count() - 1);
    });
    connect(m_pExportDataButton, &QPushButton::clicked, this, [this] { lumi::ui::showDataExport(this); });
    connect(m_pImportDataButton, &QPushButton::clicked, this,
            [this] {
                lumi::ui::showDataImport(this, services().tryResolve<IEventBus>(),
                                           lumi::ui::freezeAudioOf(services().tryResolve<IAudioEngine>()).rate);
            });
    if (m_pBundledFromProjectCheckBox != nullptr)
        connect(m_pBundledFromProjectCheckBox, &QCheckBox::toggled, this,
                [](bool checked) { lumi::core::bundled::setProjectFirst(checked); });
    connect(m_pAvsRenderScaleSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [](int value) {
                QSettings settings;
                settings.setValue(QStringLiteral("import/avsRenderScaleDivisor"),
                                  value);
            });
    connect(m_pMilkBufferChangeCombo,
            QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (index < 0) return;
                const QString key =
                    m_pMilkBufferChangeCombo->itemData(index).toString();
                QSettings settings;
                settings.setValue(QStringLiteral("milkdrop/bufferChange"), key);
                m_pMilkBufferFadingSpinBox->setEnabled(
                    key == QLatin1String("fading"));
                m_pMilkBufferFadeOutSpinBox->setEnabled(
                    key == QLatin1String("ausblenden"));
            });
    connect(m_pMilkBufferFadingSpinBox,
            QOverload<int>::of(&QSpinBox::valueChanged), this, [](int value) {
                QSettings settings;
                settings.setValue(
                    QStringLiteral("milkdrop/bufferFadingPercent"), value);
            });
    connect(m_pMilkBufferFadeOutSpinBox,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [](double value) {
                QSettings settings;
                settings.setValue(QStringLiteral("milkdrop/bufferFadeSec"),
                                  value);
            });

    connect(m_pMilkViewFadeCheckBox, &QCheckBox::toggled, this,
            [](bool checked) {
                QSettings settings;
                settings.setValue(QStringLiteral("milkdrop/viewBlend"), checked);
            });

    // Editor tab (Beautify format, S69) — values take effect on the next
    // Beautify click (formatOptionsFromSettings reads afresh on each call).
    connect(m_pEditorIndentSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [](int value) {
                QSettings settings;
                settings.setValue(QStringLiteral("editor/indentWidth"), value);
            });
    connect(m_pEditorOpSpacesCheckBox, &QCheckBox::toggled, this,
            [](bool checked) {
                QSettings settings;
                settings.setValue(QStringLiteral("editor/spaceAroundOperators"),
                                  checked);
            });
    connect(m_pEditorMaxBlankSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [](int value) {
                QSettings settings;
                settings.setValue(QStringLiteral("editor/maxBlankLines"), value);
            });
}

void SettingsPanel::populateAudioDevices()
{
    m_pAudioDeviceCombo->clear();
    m_pAudioDeviceCombo->addItem(tr("Default Device"), -1);
    
    // Get devices from audio engine
    auto* audioEngine = services().tryResolve<IAudioEngine>();
    if (audioEngine != nullptr)
    {
        auto devices = audioEngine->getDevices();
        for (const auto& device : devices)
        {
            m_pAudioDeviceCombo->addItem(device.name, device.id);
        }
    }
    
    BasicLogger::logDebug("SettingsPanel: Populated " + 
                          std::to_string(m_pAudioDeviceCombo->count()) + " audio devices");
}
