/**
 ****************************************************************************************
 * @file   MainWindow.cpp
 * @brief  Main Application Window Implementation - Qt6 Tutorial
 *         Uses Qt-ADS for dockable visualizer panels
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 ****************************************************************************************
 */

// =============================================================================
// Includes
// =============================================================================

#include "pch.h"
#include "UI/MainWindow.hpp"
#include "AppInfo.hpp"  // Name/version from Solution.json (S73)
#include "UI/managers/DockManager.hpp"
#include "UI/managers/MenuManager.hpp"
#include "UI/managers/ScreenshotManager.hpp"
#include "UI/managers/ShortcutManager.hpp"
#include "UI/managers/DialogManager.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"  // write the karaoke store (S89)
#include "UI/panels/KaraokePanel.hpp"                   // setKaraokeOn (KE4)
#include "UI/PresetSaving.hpp"                       // Save versus Save As (S89)
#include "UI/PresetLists.hpp"                          // Favorites / recent (S89)
#include "UI/StartupFile.hpp"                            // `LumiViz.exe <file>` (S101)
#include "UI/StartPreset.hpp"                           // running preset across the restart (S93)
#include "composer/AppConnection.hpp"                    // Composer seam N8
#include "loop/OpenLoops.hpp"                               // Loop: confirmation before quitting
#include "loop/SichttestActions.hpp"                   // Loop: actions of the Sichttest control
#include "loop/LoopPlayer.hpp"                             // Loop: sound for the visuals
#include "loop/ToneCache.hpp"                         // Loop: limit from the settings (29f)
#include "composer/SichttestActions.hpp"               // Composer seam N21
#include "sichttest/Connection.hpp"                      // Composer seam N20
#include "sichttest/AppActions.hpp"                    // Composer seam N20
#include "services/ServiceContainer.hpp"
#include "services/IEventBus.hpp"
#include "services/EventBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/CommandBus.hpp"
#include "services/LiveVideoFeed.hpp"  // camera stop in closeEvent (S70)
#include "services/MenuRegistry.hpp"
#include "services/events/UIEvents.hpp"

// Audio Services
#include "audio/AudioEvents.hpp"  // TrackChangedEvent -> Host Switcher (S82)
#include "audio/IAudioEngine.hpp"
#include "audio/BassEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/AudioPlayer.hpp"
#include "audio/IPlaylist.hpp"
#include "audio/Playlist.hpp"

// Qt
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QStatusBar>
#include <QLabel>
#include <QKeySequence>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include "audio/LyricsOnline.hpp"  // Lyrics online (S86)
#include "audio/Resume.hpp"  // Resume playback (S88)
#include "audio/LyricsSource.hpp"  // Lyrics (S86)
#include <QFileDialog>
#include <QMessageBox>
#include <QMutexLocker>

// Qt-ADS (needed for fullscreen dock state save/restore)
#include <DockManager.h>
#include <DockWidget.h>

// BasicLogger
#include <BasicLogger.h>

namespace
{

/// Pass the buffer change default (S66) from the app setting to the host —
/// under renderMutex(), BEFORE every loadMilk* call (pattern: render scale S47).
/// Nodes with a switch of their own ("Behalten"/"Löschen"/"Fading") ignore it.
void applyMilkdropBufferSwapDefault(MultiEffectVisualizer& host)
{
    using lumi::multieffect::PufferWechsel;
    QSettings settings;
    const QString key =
        settings.value(QStringLiteral("milkdrop/pufferWechsel"),
                       QStringLiteral("behalten"))
            .toString();
    const PufferWechsel mode = key == QLatin1String("loeschen")
                                    ? PufferWechsel::Loeschen
                                : key == QLatin1String("fading")
                                    ? PufferWechsel::Fading
                                : key == QLatin1String("ausblenden")
                                    ? PufferWechsel::Ausblenden
                                    : PufferWechsel::Behalten;
    const double fading =
        settings.value(QStringLiteral("milkdrop/pufferFadingProzent"), 50)
            .toInt() /
        100.0;
    const double fadeOutSec =
        settings.value(QStringLiteral("milkdrop/pufferAusblendSek"), 2.0)
            .toDouble();
    host.setMilkdropPufferWechselDefault(mode, fading, fadeOutSec);
    // View fade (S67): ~0.5 s fade-in from black over the noise seed
    // (cold start/clear wipe) — ON by default, can be switched off in the settings panel
    host.setMilkdropSichtBlende(
        settings.value(QStringLiteral("milkdrop/sichtBlende"), true).toBool());
}

} // anonymous namespace

// =============================================================================
// Construction / Destruction
// =============================================================================

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    BasicLogger::logDebug("MainWindow constructor");

    // Movement table in slices (S94): in the app the table of the Movement
    // node is built spread over several frames instead of in one piece
    // (about 0.5 s standstill per node in Full HD). Standalones and tests
    // leave the default "immediate" in place. Settings → Performance →
    // Movement Table switches to "in one piece" like the AVS original;
    // LUMIVIZ_MOVEMENT_SCHEIBE_MS changes the slice for a diagnosis
    // (0 = immediate) and takes precedence over the setting.
    {
        bool isSet = false;
        const double request =
            qEnvironmentVariable("LUMIVIZ_MOVEMENT_SCHEIBE_MS").toDouble(&isSet);
        const bool inOnePiece =
            QSettings().value(QLatin1String(MultiEffectVisualizer::kMovementEinstellung), false).toBool();
        MultiEffectVisualizer::setMovementScheibeMs(
            isSet ? request : (inOnePiece ? 0.0 : MultiEffectVisualizer::kMovementScheibeAppMs));
    }

    // Create ServiceContainer
    m_pServices = std::make_unique<ServiceContainer>();
    
    // Register EventBus service
    m_pServices->registerSingleton<IEventBus, EventBus>();

    // Register CommandBus (undo/redo) — publishes history events on the EventBus
    m_pServices->registerSingleton<ICommandBus>([](ServiceContainer& c) {
        return std::make_unique<CommandBus>(c.tryResolve<IEventBus>());
    });

    // Setup Audio Services
    setupAudioServices();

    // Hotkey layer (docs/ui/Hotkey_Konzept.md): key -> action -> event.
    // MUST come before setupUi(): the DockManager already builds the panels in
    // its constructor, and the settings panel resolves the manager while building
    // its hotkey tab. When the registration came later (setupMenuBar), the panel
    // found nothing and showed "Hotkey layer not available".
    //
    // The container owns it so that everyone sees the same instance (one
    // truth for the active assignment).
    m_pServices->registerSingleton<ShortcutManager>(
        [](ServiceContainer& c) { return std::make_unique<ShortcutManager>(c); });
    m_pServices->resolve<ShortcutManager>();  // create now: attach the filters

    // Screenshot store: one folder per program run. The start time is taken HERE
    // and not only at the first image — otherwise the folder would be named after
    // the time of the first key press (docs/ui/Screenshot_Ablage.md).
    // Without a Qt parent: the unique_ptr is the sole owner (otherwise Qt would
    // delete it a second time).
    m_pScreenshotManager =
        std::make_unique<ScreenshotManager>(QDateTime::currentDateTime());

    // The loop queries the Composer via loop/ComposerAbfragen (S128, N1 b) —
    // before setupUi(): the Loop panel is created there and queries periodically.
    lumi::composer::registerLoopQueries();

    setupUi();

    // Only now are there visualizer widgets the manager can attach to.
    m_pScreenshotManager->attach(primaryVisualizer());

    // -------------------------------------------------------------------------
    // Session Playlist
    // -------------------------------------------------------------------------
    // Restore AFTER setupUi(): the panels must exist so the Loaded event
    // reaches the PlaylistPanel. Save on aboutToQuit (same pattern as the
    // dock layout persistence in DockManager).

    restoreSessionPlaylist();

    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
        // S88 "Resume playback": record the state of the player while it is
        // still playing — BEFORE anything that stops playback on quitting
        if (auto* pPlayer = m_pServices->tryResolve<IAudioPlayer>())
            lumi::audio::saveResume(lumi::audio::statusAtQuit(*pPlayer));
        saveSessionPlaylist();
    });

    // S93: start the most recently active preset again — delayed via the
    // event loop, so that the visualizer exists when the load event
    // arrives. Until S93 the Effect Browser did this from its constructor, with
    // what IT had remembered.
    //
    // S101 (`LumiViz.exe <file>`, decision Patrik X1): a file as
    // argument takes precedence. A preset then runs instead of the most recently active one;
    // karaoke preset and composition are added further below.
    const QString startupFile =
        lumi::ui::startupfile::fromArguments(QCoreApplication::arguments());
    const lumi::ui::startupfile::Art startArt = lumi::ui::startupfile::art(startupFile);
    if (!startupFile.isEmpty())
        BasicLogger::logInfo("Start: file given as argument: " + startupFile.toStdString());
    QTimer::singleShot(0, this, [this, startupFile, startArt]() {
        auto* bus = m_pServices->tryResolve<IEventBus>();
        if (bus == nullptr) return;
        if (startArt == lumi::ui::startupfile::Art::Preset)
        {
            (void)lumi::ui::startupfile::openFile(*bus, startupFile, /*atStartup=*/true);
            return;
        }
        const QString filePath = lumi::ui::startpreset::select(lumi::ui::startpreset::bundled());
        if (filePath.isEmpty()) return;
        BasicLogger::logInfo("Start: restoring last preset: " + filePath.toStdString());
        lumi::ui::startpreset::load(*bus, filePath);
    });

    // Loop, stage 29f (TS1 a): the limit of the tone cache from the settings — before
    // anything that preloads tones (the composition below, a loop as argument)
    lumi::loop::toneCache().setLimit(static_cast<std::size_t>(lumi::loop::rememberedToneCacheLimitMb()) << 20);

    // Composer seam N4 (docs/ui/Composer_Konzept.md §12.2): if a composition was
    // loaded on quitting, it returns to the panel — with "Resume after
    // restart" its state as well. After the preset of the chain: it goes on top of it.
    QTimer::singleShot(0, this, [this]() {
        if (VisualizerWidget* widget = primaryVisualizer())
            (void)lumi::composer::restoreComposition(*widget);
    });

    // S101: the file given as argument, unless it is a preset of the chain —
    // after the preset of the chain and after restoring the composition.
    QTimer::singleShot(0, this, [this, startupFile, startArt]() {
        auto* bus = m_pServices->tryResolve<IEventBus>();
        if (bus == nullptr) return;
        if (startArt == lumi::ui::startupfile::Art::Karaoke)
            (void)lumi::ui::startupfile::openFile(*bus, startupFile, /*atStartup=*/true);
        // Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S101): a
        // .lvcomp as argument — the same path as File → Open Composition
        if (startArt == lumi::ui::startupfile::Art::Composition)
            bus->publish(lumi::composer::OpenCompositionEvent{startupFile.toStdString()});
    });

    // S88 "Resume playback" (request Patrik): if the app was quit during
    // playback last time, continue playing there — only once the
    // event loop is running (panels active, subscribers to the track change present).
    QTimer::singleShot(0, this, [this]() {
        if (!lumi::audio::resumeOn()) return;
        auto* pPlayer = m_pServices->tryResolve<IAudioPlayer>();
        if (pPlayer == nullptr) return;
        const auto status = lumi::audio::loadResume();
        if (lumi::audio::resumePlayback(*pPlayer, status))
            BasicLogger::logInfo("Resume playback: " + status.file.toStdString() + " at " +
                                 std::to_string(status.positionMs / 1000) + " s");
    });

    // Composer seam N20 (docs/ui/Composer_Konzept.md §12.2): only with
    // `--testing`, load the Sichttest control and connect it to the tester —
    // AFTER everything above, so that no action is covered by the restored
    // startup state (decision Patrik W1: the startup itself stays as it is).
    if (lumi::sichttest::requested(QCoreApplication::arguments()))
        QTimer::singleShot(0, this, [this]() {
            QString reason;
            m_pSichttest =
                lumi::sichttest::Connector::load(QCoreApplication::applicationVersion(), &reason);
            if (m_pSichttest == nullptr)
            {
                BasicLogger::logWarning("Sichttest: --testing given, but no control: " +
                                        reason.toStdString());
                return;
            }
            // Composer seam N21: the actions that call Composer code
            if (VisualizerWidget* widget = primaryVisualizer())
            {
                lumi::composer::registerSichttestActions(*m_pSichttest, *widget);
                // Composer seam N20: panels, karaoke layer, playlist and player
                lumi::sichttest::registerAppActions(*m_pSichttest, *widget);
            }
            // the Loop panel: load, play and stop, drum editor
            lumi::loop::registerSichttestActions(*m_pSichttest);
            BasicLogger::logInfo("Sichttest: --testing, " +
                                 std::to_string(m_pSichttest->actions().size()) +
                                 " actions registered, project root " +
                                 QDir::toNativeSeparators(m_pSichttest->root()).toStdString());
            (void)m_pSichttest->connect();
        });

    // -------------------------------------------------------------------------
    // Audio Update Timer
    // -------------------------------------------------------------------------
    // AudioPlayer::update() must be called regularly to:
    // - Detect track end
    // - Publish position events for UI updates
    //
    // 30 Hz (33ms) is sufficient for smooth progress bar updates
    
    m_pAudioUpdateTimer = new QTimer(this);
    m_pAudioUpdateTimer->setInterval(33);  // ~30 Hz
    connect(m_pAudioUpdateTimer, &QTimer::timeout, this, &MainWindow::onAudioUpdate);
    m_pAudioUpdateTimer->start();
    
    BasicLogger::logDebug("Audio update timer started (30 Hz)");
}

MainWindow::~MainWindow()
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Destructor with Qt-ADS
    // -------------------------------------------------------------------------
    // CRITICAL: DockManager must be destroyed BEFORE QMainWindow base destructor!
    //
    // Qt-ADS internally uses QPointer to track floating containers.
    // If we don't explicitly destroy it first, Qt's parent-child cleanup
    // can delete widgets in wrong order → dangling pointers → crash.
    //
    // Solution: Reset unique_ptr explicitly here, before base destructor runs.

    BasicLogger::logDebug("MainWindow destructor - cleaning up DockManager");
    
    if (m_pDockManager)
    {
        // Close all dock widgets first to avoid dangling references
        m_pDockManager->closeAll();
        // S144 (LZ1 a): the ads::CDockManager is a child of this window — without this it
        // (and every panel in it) would only die in the base destructor, AFTER the services
        // below. A playing Loop panel then released its mixer on a dead audio engine.
        m_pDockManager->tearDown();
        m_pDockManager.reset();
    }

    // DialogManager unsubscribes from the EventBus in its destructor —
    // it MUST die before m_pServices.reset() below (member order alone
    // would destroy it AFTER the explicit reset → access violation).
    m_pDialogManager.reset();

    // -------------------------------------------------------------------------
    // Cleanup Services
    // -------------------------------------------------------------------------
    // Audio services are managed by ServiceContainer and will be cleaned up
    // when m_pServices is destroyed (automatic via unique_ptr destructor)

    BasicLogger::logDebug("MainWindow destructor - cleaning up ServiceContainer");
    m_pServices.reset();
    
    BasicLogger::logDebug("MainWindow destructor complete");
}

// =============================================================================
// Dock Manager Access
// =============================================================================

DockManager* MainWindow::dockManager() const noexcept
{
    return m_pDockManager.get();
}

// =============================================================================
// Visualizer Access
// =============================================================================

std::vector<VisualizerWidget*> MainWindow::visualizers() const
{
    if (m_pDockManager)
    {
        return m_pDockManager->visualizers();
    }
    return {};
}

VisualizerWidget* MainWindow::primaryVisualizer() const
{
    auto vizList = visualizers();
    return vizList.empty() ? nullptr : vizList.front();
}

// =============================================================================
// Public Slots
// =============================================================================
// Note: The former requestRender()/frame timer path is gone — every
// VisualizerWidget renders on its own thread (Render_Thread_Entwurf.md).

void MainWindow::updateFpsDisplay(double fps)
{
    if (m_pFpsLabel != nullptr)
    {
        m_pFpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 1));
    }

    // Throttled FPS log (~5 s) — successor of the old frame-timer log
    static int callCount = 0;
    if ((callCount++ % 5) == 0)
    {
        BasicLogger::logDebug("FPS (render thread): " +
                              std::to_string(static_cast<int>(fps)));
    }
}

void MainWindow::onNewVisualizer()
{
    if (m_pDockManager)
    {
        // Generate unique name
        static int counter = 1;
        QString title = QString("Visualizer %1").arg(counter++);
        
        // Create in center (creates tab)
        m_pDockManager->createVisualizer(title, DockPosition::Center);
        
        BasicLogger::logInfo("Created new visualizer: " + title.toStdString());
    }
}

void MainWindow::setFrameModeOnAllVisualizers(int mode, int targetFps)
{
    // Menu index → render pacing (0 = Limited, 1 = Unlimited, 2 = VSync)
    RenderPacing pacing = RenderPacing::Limited;
    switch (mode)
    {
        case 1: pacing = RenderPacing::Unlimited; break;
        case 2: pacing = RenderPacing::VSync; break;
        default: break;
    }

    auto vizList = visualizers();
    for (auto* pViz : vizList)
    {
        if (pViz != nullptr)
        {
            pViz->setFrameMode(pacing, targetFps);
        }
    }
    BasicLogger::logDebug("Frame mode " + std::to_string(mode) + " (target " +
                          std::to_string(targetFps) + " fps) on " +
                          std::to_string(vizList.size()) + " visualizer(s)");
}

// =============================================================================
// Private Slots
// =============================================================================

void MainWindow::onVisualizerCreated(VisualizerWidget* pVisualizer)
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Visualizer Created Callback
    // -------------------------------------------------------------------------
    // This slot is called whenever a new visualizer is created.
    // Use it to:
    //   - Connect signals/slots
    //   - Set up audio data routing
    //   - Configure visualizer settings

    if (pVisualizer != nullptr)
    {
        BasicLogger::logDebug("New visualizer connected");

        // Status bar shows the FPS of the PRIMARY visualizer (the first one);
        // the value arrives queued from its render thread.
        if (visualizers().size() == 1 || primaryVisualizer() == pVisualizer)
        {
            connect(pVisualizer, &VisualizerWidget::fpsMeasured,
                    this, &MainWindow::updateFpsDisplay);
        }
    }
}

// =============================================================================
// Private Methods
// =============================================================================

void MainWindow::setupUi()
{
    BasicLogger::logDebug("MainWindow::setupUi()");

    // -------------------------------------------------------------------------
    // Window Configuration
    // -------------------------------------------------------------------------

    setWindowTitle(tr("%1 - Audio Visualizer").arg(lumi::appName()));
    resize(1280, 720);
    setMinimumSize(800, 600);

    BasicLogger::logDebug("  Window size: 1280x720 (min: 800x600)");

    // The switch of the karaoke layer from the settings — BEFORE the panels are
    // built (S110, finding Patrik): the Composer panel reads it from the renderer
    // while being built. Until S110 this was in setupEventHandlers, i.e. afterwards —
    // the Karaoke checkbox in the Composer stayed empty although the layer was on, until
    // someone toggled it (Karaoke panel and menu read the setting themselves).
    MultiEffectVisualizer::setKaraokeEbene(
        QSettings().value(QStringLiteral("karaoke/enabled"), false).toBool());

    // -------------------------------------------------------------------------
    // Create Dock Manager
    // -------------------------------------------------------------------------
    // DockManager creates the Qt-ADS CDockManager internally.
    // It takes over the central area of MainWindow.

    m_pDockManager = std::make_unique<DockManager>(*m_pServices, this);
    // S89: changing the visualizer discards the effect chain — first the
    // confirmation about unsaved changes. The same visualizer once
    // more is not a change (and not a loss).
    m_pDockManager->setVisualizerChangeGuard([this](const QString& vizId) {
        const VisualizerWidget* widget = primaryVisualizer();
        if (widget != nullptr && widget->currentVisualizerId() == vizId) return true;
        return mayReplaceChain(tr("Change Visualizer"));
    });

    // Connect signals
    connect(m_pDockManager.get(), &DockManager::visualizerCreated,
            this, &MainWindow::onVisualizerCreated);

    BasicLogger::logDebug("  DockManager created");

    // -------------------------------------------------------------------------
    // Create Dialog Manager
    // -------------------------------------------------------------------------
    // Opens dialogs from the DialogRegistry on OpenDialogEvent (e.g. "about").

    m_pDialogManager = std::make_unique<DialogManager>(*m_pServices, this);
    m_pDialogManager->subscribeToEvents();

    BasicLogger::logDebug("  DialogManager created");

    // -------------------------------------------------------------------------
    // Setup UI Components
    // -------------------------------------------------------------------------

    setupMenuBar();
    setupStatusBar();
    setupDefaultLayout();

    // -------------------------------------------------------------------------
    // Subscribe to Events
    // -------------------------------------------------------------------------
    
    setupEventHandlers();

    BasicLogger::logDebug("  UI setup complete");
}

void MainWindow::setupMenuBar()
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Menu Bar Setup with Self-Registration
    // -------------------------------------------------------------------------
    // The menu is built via the MenuRegistry system.
    // The default menus are registered automatically on first access to
    // MenuRegistry::instance() (lazy init in initDefaults()).
    //
    // MenuManager builds the QMenuBar from the registry and
    // integrates DockManager for panels/perspectives.

    // Create MenuManager
    m_pMenuManager = std::make_unique<MenuManager>(*m_pServices, this);
    
    // Build menu bar from registry
    m_pMenuManager->buildMenuBar(menuBar());
    
    // Integrate DockManager for Panels and Perspectives
    if (m_pDockManager)
    {
        // Get the Panels submenu and populate with dock widgets
        QMenu* pPanelsMenu = m_pMenuManager->menu("menu.view.panels");
        if (pPanelsMenu)
        {
            m_pDockManager->populatePanelsMenu(pPanelsMenu);
        }
        
        // Get the Perspectives submenu and populate
        QMenu* pPerspectivesMenu = m_pMenuManager->menu("menu.view.perspectives");
        if (pPerspectivesMenu)
        {
            m_pDockManager->populatePerspectivesMenu(pPerspectivesMenu);
        }
    }
    
    BasicLogger::logDebug("  Menu bar created via MenuManager");
}

void MainWindow::setupStatusBar()
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Status Bar Setup
    // -------------------------------------------------------------------------
    // QMainWindow::statusBar() creates a status bar if none exists.
    // Use addPermanentWidget() for persistent displays (like FPS).

    QStatusBar* pStatusBar = statusBar();

    // FPS display (permanent, right-aligned)
    m_pFpsLabel = new QLabel("FPS: --");
    m_pFpsLabel->setMinimumWidth(80);
    pStatusBar->addPermanentWidget(m_pFpsLabel);

    // Initial message
    pStatusBar->showMessage(tr("Ready"));

    // Feedback on the screenshot: in fullscreen the line is not visible, but
    // there the store is the evidence anyway (fehler.log + image).
    if (m_pScreenshotManager != nullptr)
    {
        connect(m_pScreenshotManager.get(), &ScreenshotManager::shotWritten, this,
                [this](const QString& file) {
                    statusBar()->showMessage(tr("Screenshot: %1").arg(file), 6000);
                });
        connect(m_pScreenshotManager.get(), &ScreenshotManager::shotFailed, this,
                [this](const QString& reason) {
                    statusBar()->showMessage(tr("Screenshot failed: %1").arg(reason),
                                             8000);
                });
    }

    BasicLogger::logDebug("  Status bar created");
}

void MainWindow::setupDefaultLayout()
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Default Docking Layout
    // -------------------------------------------------------------------------
    // -------------------------------------------------------------------------
    // Create Initial Visualizer BEFORE Layout Restore
    // -------------------------------------------------------------------------
    // Qt-ADS restoreState() can only position widgets that already exist.
    // So we must create the visualizer first, then restore the layout.
    // The layout will then move the visualizer to its saved position.
    
    auto* pVisualizer = m_pDockManager->createVisualizer(
        QString(), DockPosition::Center);  // Title is now dynamic

    if (pVisualizer != nullptr)
    {
        // Restore the most recently selected visualizer (S73). Previously
        // "multieffect" was hard-coded here — anyone working with Superscope or Pulsing
        // ended up in the multi-effect host again after every start. The multi-effect
        // stays the default for the very first start (target of the AVS import).
        QSettings settings;
        const QString wanted =
            settings
                .value(QStringLiteral("ui/lastVisualizer"),
                       QStringLiteral("multieffect"))
                .toString();
        pVisualizer->setVisualizer(wanted);

        // Record every further selection. Deliberately ONLY for the first
        // visualizer: further windows are accessories, otherwise the secondary window
        // switched last would win the default for the next start.
        connect(pVisualizer, &VisualizerWidget::visualizerChanged, this,
                [](const QString& id) {
                    if (id.isEmpty()) return;
                    QSettings s;
                    s.setValue(QStringLiteral("ui/lastVisualizer"), id);
                });

        BasicLogger::logDebug("  Default visualizer created with: " +
                              wanted.toStdString());
    }
    
    // -------------------------------------------------------------------------
    // Restore Layout AFTER all widgets are created
    // -------------------------------------------------------------------------
    // Now all widgets exist (Panels from DockManager constructor, Visualizer above).
    // Qt-ADS can restore their positions from the saved state.
    
    m_pDockManager->restoreLayout();

    // Save this as the default perspective (only if no perspectives exist)
    if (m_pDockManager->perspectiveNames().isEmpty())
    {
        m_pDockManager->savePerspective("Default");
    }

}

void MainWindow::setupEventHandlers()
{
    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Event-Driven Menu Actions
    // -------------------------------------------------------------------------
    // Menu items trigger Events via EventBus. MainWindow subscribes to these
    // events and executes the actual actions. This decouples menu definitions
    // from the implementation.
    //
    // NOTE: Most dock-related events (CreateVisualizer, ResetLayout, ChangeVisualizer,
    // TogglePanel) are now handled by DockManager. MainWindow only handles
    // events that require MainWindow-specific actions.

    auto* pEventBus = m_pServices->tryResolve<IEventBus>();
    if (pEventBus == nullptr)
    {
        BasicLogger::logWarning("EventBus not available - menu events won't work");
        return;
    }

    // Frame Mode Changed event - MainWindow-specific (emits signal)
    pEventBus->subscribe<FrameModeChangedEvent>([this](const FrameModeChangedEvent& e) {
        BasicLogger::logInfo("Frame mode changed to: " + std::to_string(e.mode));
        emit frameModeChangeRequested(e.mode);
    });

    // OpenDialogEvent is handled by the DialogManager (created in setupUI).

    // Fullscreen Toggle event — carries the requesting visualizer (or null)
    pEventBus->subscribe<ToggleFullscreenEvent>([this](const ToggleFullscreenEvent& e) {
        if (m_isFullscreen)
        {
            exitFullscreen();
        }
        else
        {
            enterFullscreen(static_cast<VisualizerWidget*>(e.sourceVisualizer));
        }
    });

    // Screenshot of the visual (hotkey Print)
    pEventBus->subscribe<ScreenshotRequestEvent>(
        [this](const ScreenshotRequestEvent&) {
            if (m_pScreenshotManager == nullptr) return;
            // In fullscreen a different widget is showing than in the window.
            m_pScreenshotManager->attach(m_isFullscreen ? m_pFullscreenVisualizer
                                                        : primaryVisualizer());
            m_pScreenshotManager->requestShot();
        });

    // Fullscreen Exit event (Esc key)
    pEventBus->subscribe<ExitFullscreenEvent>([this](const ExitFullscreenEvent&) {
        if (isFullScreen())
        {
            showNormal();
            BasicLogger::logDebug("Exited fullscreen mode");
        }
    });

    // -------------------------------------------------------------------------
    // AVS import + host effect-chain presets (Import Roadmap 5.7)
    // -------------------------------------------------------------------------
    // The active visualizer must be the Multi Effect host; chain mutation runs
    // under the widget's renderMutex() (the render thread walks the chain).
    auto findMultiEffect =
        [this]() -> std::pair<VisualizerWidget*, MultiEffectVisualizer*> {
        VisualizerWidget* widget = primaryVisualizer();
        if (widget == nullptr) return {nullptr, nullptr};
        return {widget, dynamic_cast<MultiEffectVisualizer*>(widget->visualizer())};
    };
    auto requireMultiEffect =
        [this, findMultiEffect](const char* title)
        -> std::pair<VisualizerWidget*, MultiEffectVisualizer*> {
        auto pair = findMultiEffect();
        if (pair.second == nullptr)
        {
            QMessageBox::information(this, title,
                                     tr("Select the \"Multi Effect\" visualizer first."));
        }
        return pair;
    };

    pEventBus->subscribe<ImportAvsPresetEvent>(
        [this, findMultiEffect, pEventBus](const ImportAvsPresetEvent& ev) {
            // unsaved? (S89) — unless the question has already been asked (S91)
            if (!ev.confirmed && !mayReplaceChain(tr("Import AVS Preset"))) return;
            // Auto-activate the Multi Effect host if it is not already active
            // (lets the Import Browser panel import without a manual switch).
            auto [widget, host] = findMultiEffect();
            if (host == nullptr && widget != nullptr)
            {
                widget->setVisualizer(QStringLiteral("multieffect"));
                host = dynamic_cast<MultiEffectVisualizer*>(widget->visualizer());
            }
            if (host == nullptr)
            {
                QMessageBox::information(
                    this, tr("Import AVS Preset"),
                    tr("No visualizer available to import into."));
                return;
            }

            QString path = QString::fromStdString(ev.path);
            if (path.isEmpty())
            {
                path = QFileDialog::getOpenFileName(
                    this, tr("Import AVS Preset"), QString(),
                    tr("AVS Presets (*.avs);;All Files (*)"));
            }
            if (path.isEmpty()) return;

            QStringList report;
            bool ok = false;
            {
                QMutexLocker lock(&widget->renderMutex());
                // Decision S47: import render scale from the app setting
                // (settings panel, Panels tab) — only takes effect on import.
                host->setImportRenderScaleDivisor(
                    QSettings()
                        .value(QStringLiteral("import/avsRenderScaleDivisor"), 1)
                        .toInt());
                ok = host->loadAvsFile(path, &report);
                if (ok) host->merkeKettenStand();  // freshly loaded = unchanged (S89)
            }
            if (!ok)
            {
                reportProblem(tr("Import AVS Preset"),
                              tr("Not a valid AVS preset:\n%1").arg(path));
                pEventBus->publish(AvsImportResultEvent{path.toStdString(), false, 0});
                return;
            }
            // From here on the image depends on this preset — the screenshot should
            // call it by name and put its path next to it.
            if (m_pScreenshotManager != nullptr)
            {
                setRunningPreset(QFileInfo(path).absoluteFilePath());
            }
            pEventBus->publish(EffectChainChangedEvent{});  // refresh the editor
            // ONLY problems (parser, passthrough, missing files) arrive
            // here — the expected hints such as the `_p` renames are
            // in the "Import Notes" node of the chain (decision Patrik S51). Previously
            // both went through this dialog, and a dozen renames
            // made the real problems invisible.
            reportProblem(tr("Import AVS Preset"), report);
            pEventBus->publish(AvsImportResultEvent{
                path.toStdString(), true, static_cast<int>(report.size())});
        });

    pEventBus->subscribe<ImportMilkPresetEvent>(
        [this, findMultiEffect, pEventBus](const ImportMilkPresetEvent& ev) {
            // unsaved? (S89) — unless the question has already been asked (S91)
            if (!ev.confirmed && !mayReplaceChain(tr("Import MilkDrop Preset"))) return;
            // N2 (decisions E1/E2): .milk ends up as a Milkdrop chain node in the
            // MultiEffect host — the standalone Milkdrop is history.
            auto [widget, host] = findMultiEffect();
            if (host == nullptr && widget != nullptr)
            {
                widget->setVisualizer(QStringLiteral("multieffect"));
                host = dynamic_cast<MultiEffectVisualizer*>(widget->visualizer());
            }
            if (host == nullptr)
            {
                QMessageBox::information(
                    this, tr("Import MilkDrop Preset"),
                    tr("No visualizer available to import into."));
                return;
            }

            QString path = QString::fromStdString(ev.path);
            if (path.isEmpty())
            {
                path = QFileDialog::getOpenFileName(
                    this, tr("Import MilkDrop Preset"), QString(),
                    tr("MilkDrop Presets (*.milk);;All Files (*)"));
            }
            if (path.isEmpty()) return;

            QStringList report;
            bool ok = false;
            {
                QMutexLocker lock(&widget->renderMutex());
                // Buffer change default (S66) from the app setting — applies
                // to nodes set to "App-Einstellung" (pattern: render scale S47).
                applyMilkdropBufferSwapDefault(*host);
                ok = host->loadMilkFile(path, &report);
                if (ok) host->merkeKettenStand();  // freshly loaded = unchanged (S89)
            }
            if (!ok)
            {
                reportProblem(tr("Import MilkDrop Preset"),
                              tr("Not a valid MilkDrop preset:\n%1").arg(path));
                return;
            }
            if (m_pScreenshotManager != nullptr)
            {
                setRunningPreset(QFileInfo(path).absoluteFilePath());
            }
            pEventBus->publish(EffectChainChangedEvent{});  // refresh the editor
            // "ℹ" lines are mere confirmations — report only real warnings
            QStringList warnings;
            for (const QString& line : report)
            {
                if (!line.startsWith(QStringLiteral("ℹ"))) warnings.append(line);
            }
            reportProblem(tr("Import MilkDrop Preset"), warnings);
        });

    // Song change -> renderer (S82, Host Switcher: song slot, "advance on song
    // change"). Until then TrackChangedEvent only reached the player and
    // playlist panels. The counter is process-wide and atomic — no lock.
    // S86 (decisions 3a/4a): online search for the lyrics — opt-in in the
    // settings, only when no local source provides anything; the match is
    // saved and only applies if the same track is still running.
    // S88 (KE1): karaoke layer — lyrics above every preset; switch,
    // blend mode and strength have been in the karaoke panel since S89 (the blend mode in
    // the node of the layer, see Application: applyOldKaraokeMix).
    // The switch itself already comes from the settings in setupUi — before
    // the panels are built (S110).
    auto* lyricsOnline = new lumi::audio::LyricsOnline(this);
    auto runningSong = std::make_shared<QString>();
    connect(lyricsOnline, &lumi::audio::LyricsOnline::found, this,
            [runningSong](const QString& songPath,
                            const lumi::multieffect::lyrics::Songtext& text, const QString&) {
                if (songPath == *runningSong) MultiEffectVisualizer::setSongtext(text);
            });
    // S87: status of the fetch for the lyrics table in the editor ("…downloading…")
    connect(lyricsOnline, &lumi::audio::LyricsOnline::state, this,
            [runningSong](const QString& songPath, lumi::audio::LyricsFetch status) {
                if (songPath == *runningSong) MultiEffectVisualizer::setSongtextAbruf(status);
            });
    pEventBus->subscribe<TrackChangedEvent>(
        [lyricsOnline, runningSong](const TrackChangedEvent& e) {
            // S86: the tags of the track go along — the text node inserts them into
            // templates ({title}, {artist} …)
            lumi::multieffect::texttags::SongTags tags;
            tags.title = e.track.title.toStdString();
            tags.artist = e.track.artist.toStdString();
            tags.album = e.track.album.toStdString();
            tags.year = e.track.year.toStdString();
            tags.genre = e.track.genre.toStdString();
            tags.track = e.track.trackNumber.toStdString();
            tags.file = QFileInfo(e.track.filePath).completeBaseName().toStdString();
            MultiEffectVisualizer::notifySongChanged(tags);
            // S86: look for lyrics (local sources in a fixed order) and
            // set the playback position to the start — the lyrics node runs on it
            const auto local = lumi::audio::findLyrics(e.track);
            MultiEffectVisualizer::setSongtext(local);
            // S88: the offset that applies to this track only (offsets.json)
            MultiEffectVisualizer::setSongtextTitelVersatz(
                lumi::audio::lyricsTitleOffsetMs(e.track));
            MultiEffectVisualizer::notifyPlayPosition(0);
            *runningSong = e.track.filePath;
            lumi::audio::setRunningTitle(e.track);  // S87: for "Alternatives…"
            // new track: the status of the previous fetch no longer applies
            MultiEffectVisualizer::setSongtextAbruf(lumi::audio::LyricsFetch::Ruhe);
            // nothing local: ask online — the search checks the setting
            // itself and cancels a request that is still running
            if (local.leer())
                lyricsOnline->search(e.track);
            else
                lyricsOnline->search(TrackInfo{});  // only cancel
        });
    pEventBus->subscribe<PlaybackPositionEvent>([](const PlaybackPositionEvent& e) {
        MultiEffectVisualizer::notifyPlayPosition(e.positionMs);
    });
    pEventBus->subscribe<PlaybackStateEvent>([](const PlaybackStateEvent& e) {
        MultiEffectVisualizer::notifyPlayState(e.state == PlaybackState::Playing);
    });
    // S91: the tempo goes into the extrapolation of the position between two reports
    pEventBus->subscribe<PlaybackTempoEvent>([](const PlaybackTempoEvent& e) {
        MultiEffectVisualizer::notifyPlayTempo(static_cast<double>(e.tempo));
    });

    pEventBus->subscribe<NewEffectChainEvent>(
        [this, findMultiEffect, pEventBus](const NewEffectChainEvent&) {
            // Empty chain as the starting point for a new preset. As with the
            // import, the host is activated if necessary — otherwise one would
            // have to change the visualizer first to be able to select "new".
            auto [widget, host] = findMultiEffect();
            if (host == nullptr && widget != nullptr)
            {
                widget->setVisualizer(QStringLiteral("multieffect"));
                host = dynamic_cast<MultiEffectVisualizer*>(widget->visualizer());
            }
            if (host == nullptr)
            {
                QMessageBox::information(this, tr("New Effect Chain"),
                                         tr("No visualizer available."));
                return;
            }
            // A chain can be a lot of work — do not throw it away without comment.
            // Since S89 the shared confirmation asks this, and only
            // when there really are unsaved changes.
            if (!mayReplaceChain(tr("New Effect Chain"))) return;

            lumi::multieffect::ChainNode root;
            root.params = lumi::multieffect::ListParams{};
            root.displayName = "Effect List";
            {
                QMutexLocker lock(&widget->renderMutex());
                (void)host->setChain(std::move(root));
            }
            if (m_pScreenshotManager != nullptr)
            {
                setRunningPreset(QString());
            }
            pEventBus->publish(EffectChainChangedEvent{});  // refresh the editor
        });

    // Karaoke on/off from the menu or via shortcut (KE4): the same path
    // as the checkbox in the karaoke panel; the menu check mark follows every
    // change, no matter who toggled it.
    pEventBus->subscribe<KaraokeToggleEvent>([pEventBus](const KaraokeToggleEvent&) {
        KaraokePanel::setKaraokeOn(pEventBus, !MultiEffectVisualizer::karaokeEbene());
    });
    pEventBus->subscribe<KaraokeEnabledChangedEvent>(
        [this](const KaraokeEnabledChangedEvent& e) {
            if (auto* action = findChild<QAction*>(QStringLiteral("menu.view.karaoke")))
                action->setChecked(e.enabled);
        });

    // Karaoke preset (.lvkar) from the Effect Browser (S89): load it into the karaoke
    // layer, not into the chain. Its state becomes the running layer
    // (store), the karaoke panel reads it anew.
    // The same path as in the karaoke panel: first the confirmation about unsaved
    // changes of the layer (decision 5a), then load.
    pEventBus->subscribe<LoadKaraokePresetEvent>(
        [this, findMultiEffect, pEventBus](const LoadKaraokePresetEvent& ev) {
            const QString path = QString::fromStdString(ev.path);
            auto [widget, host] = findMultiEffect();
            if (host == nullptr)
            {
                QMessageBox::information(
                    this, tr("Load Karaoke Preset"),
                    tr("The karaoke layer works with the \"Multi Effect\" visualizer."));
                return;
            }
            const KaraokePanel::Target target{host, &widget->renderMutex(), pEventBus, this};
            if (!KaraokePanel::mayReplaceKaraoke(target, tr("Load Karaoke Preset"))) return;
            QStringList report;
            // S92 (1a): the double-click also switches the layer on
            if (!KaraokePanel::loadAndShowKaraokeFile(target, path, &report))
                reportProblem(tr("Load Karaoke Preset"),
                              tr("Could not load:\n%1\n%2").arg(path, report.join(QLatin1Char('\n'))));
        });

    pEventBus->subscribe<LoadEffectChainEvent>(
        [this, findMultiEffect, pEventBus](const LoadEffectChainEvent& ev) {
            // unsaved? (S89) — Composer seam N24: unless the question has already been asked
            if (!ev.confirmed && !mayReplaceChain(tr("Load Effect Chain"))) return;
            QString path = QString::fromStdString(ev.path);
            if (path.isEmpty())
            {
                // S91: "Load…" in the chain panel offers every preset — previously only
                // .lvfx, and an .avs/.milk selected via "All Files" was
                // read as a chain and failed
                path = QFileDialog::getOpenFileName(
                    this, ev.anyPreset ? tr("Load Preset") : tr("Load Effect Chain"), QString(),
                    ev.anyPreset
                        ? tr("Presets (*.lvfx *.lvfx2 *.avs *.milk);;LumiViz Effect Chain (*.lvfx "
                             "*.lvfx2);;AVS Presets (*.avs);;MilkDrop Presets (*.milk);;All Files (*)")
                        : tr("LumiViz Effect Chain (*.lvfx *.lvfx2);;All Files (*)"));
            }
            if (path.isEmpty()) return;
            // an .avs / .milk belongs to the import — even if it came via "All
            // Files". The confirmation above applies, the import does not ask again.
            switch (lumi::ui::presetFileKind(path))
            {
                case lumi::ui::PresetFileKind::Avs:
                    pEventBus->publish(ImportAvsPresetEvent{path.toStdString(), true});
                    return;
                case lumi::ui::PresetFileKind::Milk:
                    pEventBus->publish(ImportMilkPresetEvent{path.toStdString(), true});
                    return;
                case lumi::ui::PresetFileKind::Chain:
                    break;
            }

            // .lvfx dispatch (M6/N2): a milkdrop sister document becomes a
            // Milkdrop chain node in the MultiEffect host (decision E1/E2).
            if (lumi::milkdrop::isMilkdropFile(path))
            {
                auto [widget, host] = findMultiEffect();
                if (host == nullptr && widget != nullptr)
                {
                    widget->setVisualizer(QStringLiteral("multieffect"));
                    host = dynamic_cast<MultiEffectVisualizer*>(widget->visualizer());
                }
                if (host == nullptr)
                {
                    QMessageBox::information(this, tr("Load Effect Chain"),
                                             tr("No visualizer available to load into."));
                    return;
                }
                QStringList report;
                bool ok = false;
                {
                    QMutexLocker lock(&widget->renderMutex());
                    // Buffer change default (S66) — as in the .milk import
                    applyMilkdropBufferSwapDefault(*host);
                    ok = host->loadMilkDocument(path, &report);
                    if (ok) host->merkeKettenStand();  // freshly loaded = unchanged (S89)
                }
                if (!ok)
                {
                    reportProblem(tr("Load Effect Chain"),
                                  tr("Could not load:\n%1").arg(path));
                    return;
                }
                if (m_pScreenshotManager != nullptr)
                {
                    setRunningPreset(
                        QFileInfo(path).absoluteFilePath());
                }
                pEventBus->publish(EffectChainChangedEvent{});  // refresh the editor
                QStringList warnings;
                for (const QString& line : report)
                {
                    if (!line.startsWith(QStringLiteral("ℹ"))) warnings.append(line);
                }
                reportProblem(tr("Load Milkdrop Preset"), warnings);
                return;
            }

            // Auto-activate the Multi Effect host (Import Browser loads .lvfx too).
            auto [widget, host] = findMultiEffect();
            if (host == nullptr && widget != nullptr)
            {
                widget->setVisualizer(QStringLiteral("multieffect"));
                host = dynamic_cast<MultiEffectVisualizer*>(widget->visualizer());
            }
            if (host == nullptr)
            {
                QMessageBox::information(this, tr("Load Effect Chain"),
                                         tr("No visualizer available to load into."));
                return;
            }

            QStringList report;
            bool ok = false;
            {
                QMutexLocker lock(&widget->renderMutex());
                // Milkdrop defaults here too — the chain can contain Milkdrop nodes
                // (the view fade S67 needs the state BEFORE the first
                // frame of the fresh runtime)
                applyMilkdropBufferSwapDefault(*host);
                ok = host->loadChainFile(path, &report);
                if (ok) host->merkeKettenStand();  // freshly loaded = unchanged (S89)
            }
            if (!ok)
            {
                reportProblem(tr("Load Effect Chain"),
                              tr("Could not load:\n%1").arg(path));
                return;
            }
            if (m_pScreenshotManager != nullptr)
            {
                setRunningPreset(QFileInfo(path).absoluteFilePath());
            }
            reportProblem(tr("Load Effect Chain"), report);
            pEventBus->publish(EffectChainChangedEvent{});  // refresh the editor
        });

    // Save / Save As (S89, decision Patrik 3a) — rule: UI/PresetSaving.hpp
    pEventBus->subscribe<SaveEffectChainEvent>([this](const SaveEffectChainEvent& ev) {
        // Composer seam N11 (docs/ui/Composer_Konzept.md §12.2): if Effect
        // Chain is attached to a clip of the composition, the Composer saves its
        // chain — always under a new name. Only here, when saving by hand:
        // the confirmation for the chain of the app (mayReplaceChain) stays with that chain.
        if (VisualizerWidget* widget = primaryVisualizer();
            widget != nullptr && lumi::composer::isClipChainBound(*widget))
        {
            (void)lumi::composer::saveClipChain(*widget, this);
            return;
        }
        (void)saveChain(ev.saveAs);
    });

    // Composer seam N8 (docs/ui/Composer_Konzept.md §12.2): menu File →
    // Open / Close Composition; everything else in composer/AppAnbindung
    pEventBus->subscribe<lumi::composer::OpenCompositionEvent>(
        [this](const lumi::composer::OpenCompositionEvent& ev) {
            if (VisualizerWidget* widget = primaryVisualizer())
                (void)lumi::composer::openComposition(*widget, this,
                                                        QString::fromStdString(ev.path));
        });
    pEventBus->subscribe<lumi::composer::CloseCompositionEvent>(
        [this](const lumi::composer::CloseCompositionEvent&) {
            if (VisualizerWidget* widget = primaryVisualizer())
                lumi::composer::closeComposition(*widget);
        });

    BasicLogger::logDebug("  Event handlers registered");
}

// =============================================================================
// Saving and unsaved changes (S89)
// =============================================================================

QString MainWindow::runningPreset() const
{
    return m_pScreenshotManager != nullptr ? m_pScreenshotManager->currentPreset() : QString();
}

void MainWindow::setRunningPreset(const QString& absolutePath)
{
    if (m_pScreenshotManager != nullptr) m_pScreenshotManager->setCurrentPreset(absolutePath);
    lumi::ui::PresetLists::setRunningChainPreset(absolutePath);
    // S93: record for the next start — HERE, because every load path
    // passes through here (browser, preset row, Load, Save As, import). Empty
    // (new chain) leaves the most recently named preset in place.
    lumi::ui::startpreset::savePath(absolutePath);
    // S89: loaded, imported or saved — to the top of "recent",
    // and the preset row of the effect chain panel follows
    if (!absolutePath.isEmpty())
        lumi::ui::PresetLists::rememberUsed(lumi::ui::PresetArt::Chain, absolutePath);
    if (auto* bus = m_pServices->tryResolve<IEventBus>())
    {
        bus->publish(CurrentPresetChangedEvent{absolutePath.toStdString()});
        bus->publish(PresetListsChangedEvent{});
    }
}

bool MainWindow::saveChain(bool saveAs)
{
    // N2: Milkdrop lives as a chain node — saving ALWAYS goes through the
    // chain serializer (Milkdrop nodes embed their preset). Old
    // milkdrop sister documents remain LOADable.
    VisualizerWidget* widget = primaryVisualizer();
    auto* host = widget != nullptr ? dynamic_cast<MultiEffectVisualizer*>(widget->visualizer())
                                   : nullptr;
    if (host == nullptr)
    {
        QMessageBox::information(this, tr("Save Effect Chain"),
                                 tr("Select the \"Multi Effect\" visualizer first."));
        return false;
    }

    // HG1 (design §6): chains with at least one host group are saved as
    // .lvfx2 — flat chains stay .lvfx.
    bool hasGroup = false;
    {
        QMutexLocker lock(&widget->renderMutex());
        hasGroup = lumi::multieffect::chainHasHostGroup(host->chain());
    }
    const QString running = runningPreset();

    QString path;
    if (!saveAs && lumi::ui::silentlySavable(running, hasGroup, lumi::ui::bundledFolders()))
    {
        path = running;  // "Save": the user's own file, without a dialog
    }
    else
    {
        // Suggested name (request S65): the most recently loaded/imported preset
        // — an imported AVS/MilkDrop is thus saved as a chain of the same name.
        QString suggestion;
        if (!running.isEmpty())
        {
            const QFileInfo last(running);
            suggestion = last.absolutePath() + QLatin1Char('/') + last.completeBaseName() +
                         lumi::ui::chainExtension(hasGroup);
        }
        path = QFileDialog::getSaveFileName(this, tr("Save Effect Chain"), suggestion,
                                            tr("LumiViz Effect Chain (*.lvfx *.lvfx2)"));
        if (path.isEmpty()) return false;
        if (path.endsWith(".lvfx2", Qt::CaseInsensitive)) path.chop(6);
        else if (path.endsWith(".lvfx", Qt::CaseInsensitive)) path.chop(5);
        path += lumi::ui::chainExtension(hasGroup);
    }

    bool ok = false;
    {
        QMutexLocker lock(&widget->renderMutex());
        ok = host->saveChainFile(path);
        if (ok) host->merkeKettenStand();  // from now on the chain counts as saved
    }
    if (!ok)
    {
        QMessageBox::warning(this, tr("Save Effect Chain"), tr("Could not save:\n%1").arg(path));
        return false;
    }
    // the saved file is now the running preset (until S88 it remained
    // the most recently LOADED one — the next dialog suggested the old name)
    setRunningPreset(QFileInfo(path).absoluteFilePath());
    return true;
}

bool MainWindow::mayReplaceChain(const QString& title)
{
    VisualizerWidget* widget = primaryVisualizer();
    auto* host = widget != nullptr ? dynamic_cast<MultiEffectVisualizer*>(widget->visualizer())
                                   : nullptr;
    if (host == nullptr) return true;  // no chain, nothing to lose
    bool changed = false;
    {
        QMutexLocker lock(&widget->renderMutex());
        changed = host->ketteGeaendert();
    }
    if (!changed) return true;

    // Fullscreen: no dialogs (S52) — but going one preset further with unsaved
    // changes is most probably an accident: leave fullscreen, then ask.
    if (m_isFullscreen) exitFullscreen();

    const QString running = runningPreset();
    const QString name =
        running.isEmpty() ? tr("The new effect chain") : QFileInfo(running).fileName();
    QMessageBox prompt(this);
    prompt.setIcon(QMessageBox::Question);
    prompt.setWindowTitle(title);
    prompt.setText(tr("%1 has unsaved changes.").arg(name));
    prompt.setInformativeText(tr("Save them before continuing?"));
    prompt.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    prompt.setDefaultButton(QMessageBox::Save);
    switch (prompt.exec())
    {
        case QMessageBox::Save: return saveChain(false);  // cancelled = go back
        case QMessageBox::Discard: return true;
        default: return false;
    }
}

void MainWindow::onAudioUpdate()
{
    // -------------------------------------------------------------------------
    // Audio Update Callback
    // -------------------------------------------------------------------------
    // Called ~30 times per second to update audio playback state.
    // This triggers position events for UI updates (progress bar, time display).
    
    static int updateCount = 0;
    updateCount++;
    
    auto* pPlayer = m_pServices->tryResolve<IAudioPlayer>();
    if (pPlayer != nullptr)
    {
        pPlayer->update();
        
        // =====================================================================
        // Audio Data → Visualizer
        // =====================================================================
        // Get audio stream and FFT data, then forward to visualizers
        
        auto* pEngine = m_pServices->tryResolve<IAudioEngine>();
        if (pEngine != nullptr)
        {
            // Cast to AudioPlayer to get stream handle
            auto* audioPlayer = dynamic_cast<AudioPlayer*>(pPlayer);
            if (audioPlayer != nullptr)
            {
                AudioStreamHandle stream = audioPlayer->currentStream();
                // Composer seam N13 (docs/ui/Composer_Konzept.md §12.2): if the
                // Composer leads the sound, spectrum and waveform come from its
                // mixer — the sum of the songs with their levels, the same as
                // what can be heard. Otherwise the stream of the player as always.
                if (const AudioStreamHandle mixer = lumi::composer::audioMixer();
                    mixer != INVALID_STREAM)
                {
                    stream = mixer;
                }
                // Loop (docs/audio/Loop_Konzept.md, L4): if the Loop panel plays
                // alone, spectrum and waveform come from its mixer. The
                // Composer stands above it — if it leads, the loop does not play.
                else if (const AudioStreamHandle loopMixer = lumi::loop::audioMixer();
                         loopMixer != INVALID_STREAM)
                {
                    stream = loopMixer;
                }

                if (stream != 0)  // Valid stream
                {
                    // Get FFT spectrum data (512 bins is good for visualization)
                    constexpr int FFT_SIZE = 1024;
                    std::vector<float> spectrum(FFT_SIZE);
                    
                    // Get waveform data for oscilloscope-style visualizers
                    constexpr int WAVEFORM_SIZE = 1024;
                    std::vector<float> waveform(WAVEFORM_SIZE);
                    
                    bool hasSpectrum = pEngine->getFFTData(stream, spectrum.data(), FFT_SIZE);
                    bool hasWaveform = pEngine->getWaveformData(stream, waveform.data(), WAVEFORM_SIZE);

                    // Composer seam N13, grows with N17 (S101): the mute for
                    // announcements acts on the volume, and that does not change the
                    // spectrum. If the mute profile has "Visuals follow",
                    // spectrum and waveform recede here along with the sound —
                    // otherwise the factor is 1 and nothing is touched.
                    const float muteVisibility = lumi::composer::muteFactorForVisuals();
                    if (muteVisibility < 1.0f)
                    {
                        for (float& value : spectrum) value *= muteVisibility;
                        for (float& value : waveform) value *= muteVisibility;
                    }

                    if (hasSpectrum || hasWaveform)
                    {
                        // Debug: Log first few updates
                        if (updateCount <= 5 || updateCount % 150 == 0)
                        {
                            float sum = 0.0f;
                            for (int i = 0; i < 32; ++i) sum += spectrum[i];
                            BasicLogger::logDebug("Audio FFT data: sum(0-31)=" + 
                                                  std::to_string(sum) +
                                                  ", visualizers=" + 
                                                  std::to_string(visualizers().size()));
                        }
                        
                        // Forward to all visualizers
                        for (auto* pViz : visualizers())
                        {
                            if (pViz != nullptr)
                            {
                                // Send first half of FFT (useful frequency bins)
                                if (hasSpectrum)
                                {
                                    pViz->updateSpectrum(spectrum.data(), FFT_SIZE / 2);
                                }
                                
                                // Send waveform data for oscilloscope-style visualizers
                                if (hasWaveform)
                                {
                                    pViz->updateWaveform(waveform.data(), WAVEFORM_SIZE);
                                }
                            }
                        }

                        // Per-channel (stereo) audio for getspec/getosc L/R
                        // (additive; the mono forward above stays as the fallback).
                        const int channels = pEngine->getStreamChannels(stream);
                        if (channels >= 2 && hasWaveform)
                        {
                            std::vector<float> specI(
                                static_cast<size_t>(FFT_SIZE) * channels);
                            const bool hasStereoFFT = pEngine->getFFTDataStereo(
                                stream, specI.data(), FFT_SIZE);
                            if (hasStereoFFT)
                            {
                                // Composer seam N13 / N17: as above
                                if (muteVisibility < 1.0f)
                                    for (float& value : specI) value *= muteVisibility;
                                for (auto* pViz : visualizers())
                                {
                                    if (pViz != nullptr)
                                    {
                                        pViz->updateAudioStereo(
                                            specI.data(), FFT_SIZE / 2, waveform.data(),
                                            WAVEFORM_SIZE / channels, channels);
                                    }
                                }
                            }
                        }

                    }
                }
            }
        }
    }
}

void MainWindow::setupAudioServices()
{
    // -------------------------------------------------------------------------
    // Audio Services Initialization
    // -------------------------------------------------------------------------
    // IMPORTANT: ServiceContainer uses std::mutex (not recursive_mutex).
    // Calling resolve() inside a factory causes deadlock because the mutex
    // is already held by the outer tryResolve() call.
    //
    // Solution: Register services without nested resolve() calls, then
    // manually wire them together after all are created.
    
    // 1. Register BassEngine (no dependencies)
    m_pServices->registerSingleton<IAudioEngine>([](ServiceContainer& /*c*/) {
        auto engine = std::make_unique<BassEngine>();
        if (!engine->initialize())
        {
            BasicLogger::logError("Failed to initialize BassEngine!");
            return std::unique_ptr<IAudioEngine>(nullptr);
        }
        BasicLogger::logDebug("  BassEngine initialized");
        return std::unique_ptr<IAudioEngine>(engine.release());
    });
    
    // 2. Get EventBus reference (already registered, no factory call)
    auto& eventBus = m_pServices->resolve<IEventBus>();
    
    // 3. Force BassEngine initialization now
    auto* pEngine = m_pServices->tryResolve<IAudioEngine>();
    if (pEngine == nullptr)
    {
        BasicLogger::logError("Failed to create BassEngine!");
        return;
    }
    
    // 4. Register Playlist with captured EventBus reference
    m_pServices->registerSingleton<IPlaylist>([&eventBus](ServiceContainer& /*c*/) {
        auto playlist = std::make_unique<Playlist>(eventBus);
        BasicLogger::logDebug("  Playlist created");
        return std::unique_ptr<IPlaylist>(playlist.release());
    });
    
    // 5. Force Playlist initialization
    auto* pPlaylist = m_pServices->tryResolve<IPlaylist>();
    
    // 6. Register AudioPlayer with captured references (no resolve() in factory!)
    m_pServices->registerSingleton<IAudioPlayer>(
        [pEngine, &eventBus, pPlaylist](ServiceContainer& /*c*/) {
            auto player = std::make_unique<AudioPlayer>(*pEngine, eventBus);
            
            if (pPlaylist != nullptr)
            {
                player->setPlaylist(pPlaylist);
                BasicLogger::logDebug("  AudioPlayer connected to Playlist");
            }
            
            BasicLogger::logDebug("  AudioPlayer created");
            return std::unique_ptr<IAudioPlayer>(player.release());
        });
    
    // 7. Force AudioPlayer initialization
    auto* pPlayer = m_pServices->tryResolve<IAudioPlayer>();
    
    if (pEngine != nullptr && pPlaylist != nullptr && pPlayer != nullptr)
    {
        BasicLogger::logInfo("Audio services initialized successfully");
    }
    else
    {
        BasicLogger::logError("Failed to initialize some audio services!");
    }
}

// =============================================================================
// Session Playlist Persistence
// =============================================================================

namespace
{
    /**
     * @brief Directory + file path of the auto-saved session playlist.
     */
    QString sessionPlaylistDir()
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }

    QString sessionPlaylistPath()
    {
        return sessionPlaylistDir() + QStringLiteral("/session.m3u8");
    }

    constexpr const char* SESSION_INDEX_KEY = "playlist/sessionIndex";
}

void MainWindow::saveSessionPlaylist()
{
    auto* pPlaylist = m_pServices->tryResolve<IPlaylist>();
    if (pPlaylist == nullptr)
    {
        return;
    }

    const QString filePath = sessionPlaylistPath();
    QSettings settings;

    if (pPlaylist->isEmpty())
    {
        // No playlist loaded: remove session data so the next start
        // does not restore a stale list
        QFile::remove(filePath);
        settings.remove(QLatin1String(SESSION_INDEX_KEY));
        BasicLogger::logDebug("Session playlist: empty - nothing to save");
        return;
    }

    QDir().mkpath(sessionPlaylistDir());

    if (pPlaylist->save(filePath))
    {
        settings.setValue(QLatin1String(SESSION_INDEX_KEY), pPlaylist->currentIndex());
        BasicLogger::logInfo("Session playlist saved: " + filePath.toStdString() +
                             " (" + std::to_string(pPlaylist->count()) + " tracks)");
    }
    else
    {
        BasicLogger::logWarning("Failed to save session playlist: " +
                                filePath.toStdString());
    }
}

void MainWindow::restoreSessionPlaylist()
{
    auto* pPlaylist = m_pServices->tryResolve<IPlaylist>();
    if (pPlaylist == nullptr)
    {
        return;
    }

    const QString filePath = sessionPlaylistPath();
    if (!QFile::exists(filePath))
    {
        BasicLogger::logDebug("Session playlist: no session file - starting empty");
        return;
    }

    if (!pPlaylist->load(filePath))
    {
        BasicLogger::logWarning("Failed to load session playlist: " +
                                filePath.toStdString());
        return;
    }

    // Restore current track selection (does NOT start playback)
    const QSettings settings;
    const int index = settings.value(QLatin1String(SESSION_INDEX_KEY), -1).toInt();
    if (index >= 0 && index < pPlaylist->count())
    {
        pPlaylist->setCurrentIndex(index);
    }

    BasicLogger::logInfo("Session playlist restored: " +
                         std::to_string(pPlaylist->count()) + " tracks" +
                         (index >= 0 ? ", current index " + std::to_string(index) : ""));
}

// =============================================================================
// Fullscreen
// =============================================================================

void MainWindow::toggleFullscreen()
{
    if (m_isFullscreen)
    {
        exitFullscreen();
    }
    else
    {
        enterFullscreen();
    }
}

void MainWindow::enterFullscreen(VisualizerWidget* requested)
{
    if (m_isFullscreen)
    {
        return;
    }

    // The requesting visualizer (double-click/Esc source) wins; menu/F11
    // fall back to the primary one
    VisualizerWidget* visualizer = (requested != nullptr) ? requested
                                                          : primaryVisualizer();
    if (visualizer == nullptr)
    {
        BasicLogger::logWarning("No visualizer available for fullscreen");
        return;
    }

    // Find the ADS dock hosting the visualizer (to re-embed on exit)
    ads::CDockWidget* dock = nullptr;
    for (QWidget* p = visualizer->parentWidget(); p != nullptr; p = p->parentWidget())
    {
        dock = qobject_cast<ads::CDockWidget*>(p);
        if (dock != nullptr)
        {
            break;
        }
    }
    if (dock == nullptr)
    {
        BasicLogger::logWarning("Fullscreen: no hosting dock found");
        return;
    }

    m_pFullscreenVisualizer = visualizer;
    m_pFullscreenDock = dock;
    m_isFullscreen = true;

    // TRUE fullscreen: take the widget OUT of the dock and show it as a
    // borderless top-level window — no tab bar, no dock title, no side tabs.
    // The main window stays untouched behind it. The GL surface is recreated
    // by the reparenting; the render thread handles that (design §4).
    // Hide BEFORE reparenting: no transient top-level flash / stale regions.
    // Diagnosis (S84, finding "freeze when switching to fullscreen"): duration per step.
    QElapsedTimer clock;
    clock.start();
    std::string steps;
    const auto mark = [&](const char* name) {
        steps += std::string(" ") + name + "=" + std::to_string(clock.restart()) + "ms";
    };
    visualizer->hide();
    mark("hide");
    dock->takeWidget();
    mark("takeWidget");
    visualizer->setParent(nullptr);
    mark("setParent");
    visualizer->showFullScreen();
    mark("showFullScreen");

    // Keyboard focus must land in the embedded GL window, otherwise Esc
    // never reaches it (the reparented native child starts unfocused)
    visualizer->activateWindow();
    visualizer->setFocus();
    visualizer->activateGLWindow();
    mark("focus");

    BasicLogger::logInfo("Entered fullscreen mode (top-level visualizer);" + steps);
}

void MainWindow::reportProblem(const QString& title, const QString& problem)
{
    reportProblem(title, QStringList{problem});
}

void MainWindow::reportProblem(const QString& title, const QStringList& problems)
{
    if (problems.isEmpty()) return;

    // Fullscreen: NO dialog. It ended up behind the borderless window, blocked
    // the show and got in the way after every second preset while browsing
    // (requirement Patrik, Session 52). Instead log + image.
    if (m_isFullscreen && m_pScreenshotManager != nullptr)
    {
        m_pScreenshotManager->attach(m_pFullscreenVisualizer);
        m_pScreenshotManager->reportProblem(title, problems);
        return;
    }

    QMessageBox::warning(this, title,
                         problems.size() == 1
                             ? problems.front()
                             : tr("%1 problem(s):\n\n%2")
                                   .arg(problems.size())
                                   .arg(problems.mid(0, 20).join(QLatin1Char('\n'))));
}

void MainWindow::exitFullscreen()
{
    if (!m_isFullscreen)
    {
        return;
    }

    m_isFullscreen = false;

    // Re-embed the visualizer into its dock. Order matters: hide FIRST and
    // drop the fullscreen state invisibly — showNormal() on the still
    // top-level widget briefly showed a plain window and left stale
    // native-window regions behind.
    // Diagnosis (S84, finding "freeze when switching to fullscreen"): duration per step.
    QElapsedTimer clock;
    clock.start();
    std::string steps;
    const auto mark = [&](const char* name) {
        steps += std::string(" ") + name + "=" + std::to_string(clock.restart()) + "ms";
    };
    if (m_pFullscreenVisualizer != nullptr && m_pFullscreenDock != nullptr)
    {
        m_pFullscreenVisualizer->hide();
        mark("hide");
        m_pFullscreenVisualizer->setWindowState(Qt::WindowNoState);
        mark("windowState");
        m_pFullscreenDock->setWidget(m_pFullscreenVisualizer);
        mark("setWidget");
        m_pFullscreenVisualizer->show();
        mark("show");
        m_pFullscreenDock->raise();
        mark("raise");

        // Native handle resync: after reparenting FROM top-level, Qt leaves
        // the facade's native window at a stale absolute position (measured
        // -7,-30 — the "doubled bar" strip). Recreating the native handles
        // rebuilds the parent chain; the render thread rides the same
        // surface-destroy/expose cycle as when undocking.
        QPointer<VisualizerWidget> viz = m_pFullscreenVisualizer;
        QTimer::singleShot(0, this, [viz]() {
            if (viz != nullptr)
            {
                QElapsedTimer t;
                t.start();
                viz->recreateNativeWindow();
                BasicLogger::logInfo("Fullscreen exit: recreateNativeWindow=" +
                                     std::to_string(t.elapsed()) + "ms");
            }
        });
    }

    m_pFullscreenVisualizer = nullptr;
    m_pFullscreenDock = nullptr;

    BasicLogger::logInfo("Exited fullscreen mode;" + steps);
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    // Esc exits fullscreen
    if (event->key() == Qt::Key_Escape && m_isFullscreen)
    {
        exitFullscreen();
        event->accept();
        return;
    }

    // Pass to parent for normal handling
    QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // S89: unsaved changes to the chain? Cancel keeps the window open.
    if (!mayReplaceChain(tr("Quit LumiViz")))
    {
        event->ignore();
        return;
    }
    // Composer seam N10 (docs/ui/Composer_Konzept.md §12.2): the same question
    // for an edited composition
    if (VisualizerWidget* widget = primaryVisualizer();
        widget != nullptr &&
        !lumi::composer::mayReplaceComposition(*widget, this, tr("Quit LumiViz")))
    {
        event->ignore();
        return;
    }
    // and for an edited loop in the Loop panel (docs/audio/Loop_Konzept.md §4c)
    if (!lumi::loop::mayQuit(tr("Quit LumiViz")))
    {
        event->ignore();
        return;
    }
    BasicLogger::logInfo("MainWindow closed - quitting application");
    // Camera feeds are deliberately NOT stopped here (S70, third attempt):
    // a DYING MF/D3D pipeline during the GL teardown jams
    // the GPU channel (the main thread hung in nvoglv64). Order now:
    // barrier at aboutToQuit (no more restarts), tear down GL/windows
    // while the camera keeps running normally, AFTER THAT the camera stop in
    // Application::shutdown (LiveVideoFeed::shutDown).
    QMainWindow::closeEvent(event);
    QCoreApplication::quit();
}

// =============================================================================
// A file from another start (S101, core/EinzelInstanz)
// =============================================================================

void MainWindow::openHandedOverFile(const QString& file)
{
    // to the front — also from the minimized state
    setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
    show();
    raise();
    activateWindow();

    if (file.isEmpty()) return;
    BasicLogger::logInfo("File handed over by another start: " + file.toStdString());
    auto* bus = m_pServices->tryResolve<IEventBus>();
    if (bus == nullptr) return;
    // Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S101): a .lvcomp —
    // the same path as File → Open Composition, with the confirmation if there is anything unsaved
    if (lumi::ui::startupfile::art(file) == lumi::ui::startupfile::Art::Composition)
    {
        bus->publish(lumi::composer::OpenCompositionEvent{file.toStdString()});
        return;
    }
    (void)lumi::ui::startupfile::openFile(*bus, file, /*atStartup=*/false);
}
