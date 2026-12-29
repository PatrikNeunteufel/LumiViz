/**
 ****************************************************************************************
 * @file   Application.cpp
 * @brief  Application Implementation - Qt6 Tutorial
 *         Custom event loop with configurable frame modes
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 *
 * @details
 * This file demonstrates:
 *   - Pimpl pattern for Qt encapsulation
 *   - Custom main loop with processEvents()
 *   - Three frame timing modes (Limited, Unlimited, VSync)
 *   - Real-time FPS measurement
 *   - BasicLogger integration
 *
 * @see Application.hpp for public interface
 * @see Application.md for detailed documentation
 ****************************************************************************************
 */

// =============================================================================
// Includes
// =============================================================================

#include "pch.h"
#include "Application.hpp"
#include "AppInfo.hpp"  // Name/version from Solution.json (S73)
#include "UI/MainWindow.hpp"
#include "UI/StartupFile.hpp"       // `LumiViz.exe <file>` (S101)
#include "core/SingleInstance.hpp"  // one running app per exe (S101)
#include "sichttest/Connection.hpp"  // Composer seam N20: `--testing` while the app is running
#include "core/GpuInfo.hpp"
#include "core/Language.hpp"
#include "loop/Instrument.hpp"  // setLocalInstruments (36-10d)
#include "core/GpuPreference.hpp"
#include "core/SettingNames.hpp"
#include "services/LiveVideoFeed.hpp"    // Feed stop after GL teardown (S70)
#include "services/VideoFrameCache.hpp"  // Decoder thread teardown (S71)
#include "visualizers/modules/ColorGradientModule.hpp"
#include "visualizers/modules/processing/SmoothingModule.hpp"
#include "visualizers/modules/source/AudioSourceModule.hpp"

// Qt includes
#include <QApplication>
#include <QLockFile>    // Composer seam N20
#include <QMessageBox>  // Composer seam N20
#include <QSettings>  // Migration of the MyViz settings (S73)
#include <QDir>
#include <QStandardPaths>

#include "visualizers/MultiEffectVisualizer.hpp"  // Store of the karaoke layer (KE2)
#include <QTimer>

// BasicLogger - Logging for GUI Applications
#include <BasicLogger.h>

// Standard Library
#include <chrono>
#include <cstdlib>
#include <thread>

// =============================================================================
// Helper: FrameMode to String
// =============================================================================

namespace
{

/**
 * @brief Converts FrameMode enum to readable string.
 * @param mode The FrameMode to convert
 * @return String representation
 */
const char* frameModeToString(FrameMode mode)
{
    switch (mode)
    {
        case FrameMode::Limited:   return "Limited";
        case FrameMode::Unlimited: return "Unlimited";
        case FrameMode::VSync:     return "VSync";
        default:                   return "Unknown";
    }
}

/**
 * @brief Migrates the settings from the MyViz era (S73, one-time).
 *
 * Before the renaming they were stored under organization "MyViz Project" /
 * application "MyViz"; now under "LumiViz Project" / "LumiViz". Without the
 * migration everything would seem lost: window layout, hotkeys,
 * GPU choice, most recently loaded preset.
 *
 * Copying happens ONLY if there is nothing at the new place yet — a second run
 * must not overwrite later changes with old values. The old
 * values stay in place (no deletion): anyone who falls back to an older
 * version finds them unchanged.
 */
void migrateOldSettings()
{
    QSettings fresh;
    if (!fresh.allKeys().isEmpty()) return;  // already set up — nothing to do

    QSettings old(QStringLiteral("MyViz Project"), QStringLiteral("MyViz"));
    const QStringList key = old.allKeys();
    if (key.isEmpty()) return;  // new installation — nothing to fetch

    for (const QString& k : key)
    {
        fresh.setValue(k, old.value(k));
    }
    fresh.sync();

    BasicLogger::logInfo("Settings from the MyViz days taken over: " +
                         std::to_string(key.size()) + " keys");
}

} // anonymous namespace

// =============================================================================
// Private Implementation (Pimpl Pattern)
// =============================================================================

struct Application::Impl
{
    // -------------------------------------------------------------------------
    // Application Metadata
    // -------------------------------------------------------------------------
    // Name and version come from Solution.json (S73) — see AppInfo.hpp.
    // Do NOT hard-code them again: this very spot used to hold a second
    // version that was never kept up to date.
    std::string name{lumi::appName().toStdString()};
    std::string version{lumi::appVersion().toStdString()};
    std::vector<std::string> args;

    // -------------------------------------------------------------------------
    // Qt Objects
    // -------------------------------------------------------------------------
    std::unique_ptr<QApplication> pQtApp;
    std::unique_ptr<MainWindow> pMainWindow;
    QTimer* pFrameTimer{nullptr};  // Owned by QApplication (parent-child)
    /// S101: lock and channel of the one running app; empty with `--new-instance`
    std::unique_ptr<lumi::core::SingleInstance> pInstance;
    bool handedOver{false};  ///< S101: this start has handed over to the running app

    // -------------------------------------------------------------------------
    // GPU Selection
    // -------------------------------------------------------------------------
    std::vector<GpuDevice> availableGpus;

    // -------------------------------------------------------------------------
    // Frame Mode Configuration
    // -------------------------------------------------------------------------
    FrameMode frameMode{FrameMode::Limited};  // Default: Limited at 60 FPS
    int targetFps{60};                         // Target FPS for Limited mode

    // Calculated frame duration for Limited mode
    std::chrono::microseconds frameDuration{16667};  // 1000000 / 60

    // -------------------------------------------------------------------------
    // Frame Statistics
    // -------------------------------------------------------------------------
    uint64_t frameCount{0};          // Total frames since run()
    double currentFps{0.0};          // Measured FPS (updated every second)

    // FPS measurement helper
    uint64_t fpsFrameCount{0};       // Frames in current second
    std::chrono::steady_clock::time_point fpsStartTime;

    // -------------------------------------------------------------------------
    // Helper Methods
    // -------------------------------------------------------------------------

    /**
     * @brief Updates the frame duration based on target FPS.
     */
    void updateFrameDuration()
    {
        if (targetFps > 0)
        {
            frameDuration = std::chrono::microseconds(1000000 / targetFps);
        }
    }

    /**
     * @brief Measures and updates FPS statistics.
     *
     * Call this once per frame. Updates currentFps every second.
     */
    void measureFps()
    {
        frameCount++;
        fpsFrameCount++;

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - fpsStartTime);

        // Update FPS every second
        if (elapsed.count() >= 1000)
        {
            currentFps = static_cast<double>(fpsFrameCount) * 1000.0 /
                         static_cast<double>(elapsed.count());

            // Reset for next measurement
            fpsStartTime = now;
            fpsFrameCount = 0;
        }
    }

    /**
     * @brief Resets FPS measurement counters.
     */
    void resetFpsMeasurement()
    {
        frameCount = 0;
        currentFps = 0.0;
        fpsFrameCount = 0;
        fpsStartTime = std::chrono::steady_clock::now();
    }
    
    /**
     * @brief Updates the frame timer interval based on current frame mode.
     */
    void updateTimerInterval()
    {
        if (pFrameTimer == nullptr)
        {
            return;
        }
        
        switch (frameMode)
        {
            case FrameMode::Limited:
            {
                int intervalMs = 1000 / targetFps;
                pFrameTimer->setInterval(intervalMs);
                BasicLogger::logDebug("Timer interval set to " + std::to_string(intervalMs) + "ms (Limited)");
                break;
            }
            
            case FrameMode::Unlimited:
            {
                pFrameTimer->setInterval(0);
                BasicLogger::logDebug("Timer interval set to 0ms (Unlimited)");
                break;
            }
            
            case FrameMode::VSync:
            {
                pFrameTimer->setInterval(1);
                BasicLogger::logDebug("Timer interval set to 1ms (VSync)");
                break;
            }
        }
    }
};

// =============================================================================
// Construction / Destruction
// =============================================================================

Application::Application()
    : m_impl{std::make_unique<Impl>()}
{
    // -------------------------------------------------------------------------
    // Initialize Logging FIRST
    // -------------------------------------------------------------------------
    BasicLogger::setLogFile((lumi::appName() + QStringLiteral(".log")).toStdString());
    BasicLogger::setLogLevel(BasicLogger::Level::Debug);

    BasicLogger::logInfo("===========================================");
    BasicLogger::logInfo("Application constructor");
    BasicLogger::logInfo("Default FrameMode: " + 
                         std::string(frameModeToString(m_impl->frameMode)));
    BasicLogger::logInfo("Default Target FPS: " + std::to_string(m_impl->targetFps));
}

Application::~Application()
{
    // Ensure proper shutdown
    if (m_initialized)
    {
        shutdown();
    }

    BasicLogger::logInfo("Application destructor complete");
    BasicLogger::logInfo("Total frames: " + std::to_string(m_impl->frameCount));
    BasicLogger::logInfo("===========================================");

    BasicLogger::closeLogFile();
}

// =============================================================================
// Lifecycle
// =============================================================================

bool Application::init(int argc, char* argv[])
{
    // -------------------------------------------------------------------------
    // Guard: Prevent double initialization
    // -------------------------------------------------------------------------
    if (m_initialized)
    {
        BasicLogger::logWarning("Application::init() - Already initialized!");
        return false;
    }

    BasicLogger::logInfo("Application::init() starting...");

    // -------------------------------------------------------------------------
    // Store command line arguments
    // -------------------------------------------------------------------------
    m_impl->args.clear();
    m_impl->args.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i)
    {
        m_impl->args.emplace_back(argv[i]);
        BasicLogger::logDebug("  argv[" + std::to_string(i) + "] = " + argv[i]);
    }

    // -------------------------------------------------------------------------
    // GPU Enumeration
    // -------------------------------------------------------------------------
    // Enumerate GPUs BEFORE creating QApplication (for logging purposes).
    // Which GPU actually renders steers the per-app Windows entry
    // UserGpuPreferences (core/GpuPreference), applied by the OS at process
    // start — configurable in the Settings panel, a change restarts the app.

    BasicLogger::logInfo("Enumerating GPUs...");
    m_impl->availableGpus = GpuInfo::enumerate();
    GpuInfo::logGpuInfo(m_impl->availableGpus);

    // -------------------------------------------------------------------------
    // Create QApplication
    // -------------------------------------------------------------------------
    BasicLogger::logDebug("Creating QApplication...");
    m_impl->pQtApp = std::make_unique<QApplication>(argc, argv);

    const auto storedGpuMode = GpuPreference::readForExecutable(
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath())
            .toStdWString());
    BasicLogger::logInfo(std::string("Stored GPU preference: ") +
                         (storedGpuMode.has_value()
                              ? GpuPreference::modeToString(*storedGpuMode)
                              : "none (Windows decides)"));

    m_impl->pQtApp->setApplicationName(QString::fromStdString(m_impl->name));
    m_impl->pQtApp->setApplicationVersion(QString::fromStdString(m_impl->version));
    m_impl->pQtApp->setOrganizationName(QStringLiteral("LumiViz Project"));
    lumi::loop::setLocalInstruments(true);  // 36-10d: before anything reads the instruments

    // The language before the first text: messages of the start use it, too.
    (void)lumi::core::language::load(*m_impl->pQtApp, lumi::core::language::stored());

    // -------------------------------------------------------------------------
    // One running app per exe (S101, decisions Patrik X1: a, X1b: a)
    // -------------------------------------------------------------------------
    // If this exe is already running, it receives the file of this start (from a
    // double-click in Explorer, for instance) and brings its window to the front; this start
    // ends here. BEFORE anything that touches settings, audio or the window.
    // `--new-instance` deliberately starts another app.
    {
        const QStringList arguments = QCoreApplication::arguments();
        if (lumi::core::SingleInstance::newInstanceRequested(arguments))
        {
            BasicLogger::logInfo("Single instance: --new-instance given, starting a further app");
        }
        else
        {
            const QString name =
                lumi::core::SingleInstance::nameFor(QCoreApplication::applicationFilePath());
            // Composer seam N20 (docs/ui/Composer_Konzept.md §12.2; decision
            // Patrik LV-5: a): with `--testing` this start hands nothing over to a
            // running app — that app would not have loaded the sichttest
            // controller. It says so and ends with return code 1.
            if (lumi::sichttest::requested(arguments))
            {
                QLockFile probe(lumi::core::SingleInstance::lockFile(name));
                probe.setStaleLockTime(0);  // orphaned = the process is no longer alive
                if (!probe.tryLock(0))
                {
                    BasicLogger::logWarning("Sichttest: --testing given, but LumiViz is already "
                                            "running — this start ends");
                    QMessageBox::warning(nullptr, QStringLiteral("LumiViz"),
                                         QObject::tr("LumiViz is already running. Close it and "
                                                     "start again with --testing."));
                    return false;
                }
                probe.unlock();
            }
            m_impl->pInstance = std::make_unique<lumi::core::SingleInstance>();
            const QString file = lumi::ui::startupfile::fromArguments(arguments);
            switch (m_impl->pInstance->start(name, file))
            {
                case lumi::core::SingleInstance::Role::HandedOver:
                    BasicLogger::logInfo("Single instance: LumiViz is already running — handed over" +
                                         (file.isEmpty() ? std::string(" (no file)")
                                                          : ": " + file.toStdString()));
                    m_impl->pInstance.reset();
                    m_impl->handedOver = true;
                    return false;
                case lumi::core::SingleInstance::Role::Alone:
                    BasicLogger::logWarning("Single instance: another LumiViz holds the lock but did "
                                            "not answer — starting on its own");
                    break;
                case lumi::core::SingleInstance::Role::First:
                    break;
            }
        }
    }

    // Migrate settings from the MyViz era (S73, one-time).
    //
    // Organization and application name form the QSettings path. With the
    // renaming MyViz -> LumiViz it points elsewhere, and without this
    // step every existing user would face a bare app:
    // window layout, hotkeys, GPU choice, most recently loaded preset — all
    // seemingly gone, although it is just next door.
    migrateOldSettings();

    // Keys that were German take their values along to the English names, once.
    {
        QSettings settings;
        if (const int taken = lumi::core::renameOldSettings(settings); taken > 0)
            BasicLogger::logInfo("Settings: " + std::to_string(taken) + " values taken over to their new names");
    }

    // -------------------------------------------------------------------------
    // Initialize User Presets Directory
    // -------------------------------------------------------------------------
    // Must be done AFTER QApplication (for QStandardPaths) but BEFORE MainWindow
    // (which creates visualizers that need to load user presets)
    QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    
    std::string gradientPresetsDir = (appData + "/presets/gradients").toStdString();
    lumi::modules::ColorGradientModule::setUserPresetsDirectory(gradientPresetsDir);
    BasicLogger::logInfo("Gradient presets directory: " + gradientPresetsDir);
    
    std::string smoothingPresetsDir = (appData + "/presets/smoothing").toStdString();
    lumi::modules::SmoothingModule::setUserPresetsDirectory(smoothingPresetsDir);
    BasicLogger::logInfo("Smoothing presets directory: " + smoothingPresetsDir);
    
    std::string audioPresetsDir = (appData + "/presets/audio").toStdString();
    lumi::modules::AudioSourceModule::setUserPresetsDirectory(audioPresetsDir);
    BasicLogger::logInfo("Audio presets directory: " + audioPresetsDir);

    // Karaoke layer (KE2): the user's running layer; named
    // karaoke presets (.lvkar) are in the same folder
    MultiEffectVisualizer::setKaraokeStore(appData + QStringLiteral("/karaoke/current.lvkar"));
    // Move blend mode/strength of the layer from the settings used until S88 into the
    // store once — BEFORE the window whose visualizer loads it
    if (MultiEffectVisualizer::applyOldKaraokeMix())
        BasicLogger::logInfo("Karaoke: blend settings moved into the karaoke layer file");

    // -------------------------------------------------------------------------
    // Create MainWindow (this creates the OpenGL context)
    // -------------------------------------------------------------------------
    // NOTE: Visualizers are registered automatically via lazy-init when
    // VisualizerRegistry::instance() is first accessed (in VisualizerAutoReg.cpp)
    BasicLogger::logDebug("Creating MainWindow...");
    m_impl->pMainWindow = std::make_unique<MainWindow>();
    m_impl->pMainWindow->show();

    // S101: if another start hands over its file, the main window opens it
    if (m_impl->pInstance != nullptr)
        QObject::connect(m_impl->pInstance.get(), &lumi::core::SingleInstance::fileHandedOver,
                         m_impl->pMainWindow.get(), &MainWindow::openHandedOverFile);

    // -------------------------------------------------------------------------
    // GPU Mismatch Check
    // -------------------------------------------------------------------------
    // After OpenGL context is created, check if the correct GPU is being used
    // The actual GPU name is logged by VisualizerWidget::initializeGL()
    // We'll check in run() after the first frame when we know the active GPU

    // -------------------------------------------------------------------------
    // Initialize frame timing
    // -------------------------------------------------------------------------
    m_impl->updateFrameDuration();
    m_impl->resetFpsMeasurement();

    // -------------------------------------------------------------------------
    // Done
    // -------------------------------------------------------------------------
    m_initialized = true;
    BasicLogger::logInfo(m_impl->name + " v" + m_impl->version + " initialized");

    return true;
}

int Application::run()
{
    // -------------------------------------------------------------------------
    // Guards
    // -------------------------------------------------------------------------
    if (!m_initialized)
    {
        BasicLogger::logError("Application::run() - Not initialized!");
        return 1;
    }

    if (m_running)
    {
        BasicLogger::logWarning("Application::run() - Already running!");
        return 1;
    }

    m_running = true;
    BasicLogger::logInfo("Application::run() - Entering event loop");
    BasicLogger::logInfo("  FrameMode: " + std::string(frameModeToString(m_impl->frameMode)));
    if (m_impl->frameMode == FrameMode::Limited)
    {
        BasicLogger::logInfo("  Target FPS: " + std::to_string(m_impl->targetFps));
    }

    // Reset FPS measurement
    m_impl->resetFpsMeasurement();

    // For FPS logging interval
    auto lastFpsLog = std::chrono::steady_clock::now();

    // -------------------------------------------------------------------------
    // Qt6 Tutorial: Event Loop with exec()
    // -------------------------------------------------------------------------
    // Frame pacing lives on the visualizers' render threads now
    // (Render_Thread_Entwurf.md): no application frame timer anymore. The
    // main thread only runs the Qt event loop; the status-bar FPS comes from
    // the primary visualizer's render thread (queued signal).
    Q_UNUSED(lastFpsLog)

    // -------------------------------------------------------------------------
    // Connect MainWindow frame mode change signal
    // -------------------------------------------------------------------------
    QObject::connect(m_impl->pMainWindow.get(), &MainWindow::frameModeChangeRequested,
                     [this](int mode) {
        switch (mode)
        {
            case 0: m_impl->frameMode = FrameMode::Limited;   break;
            case 1: m_impl->frameMode = FrameMode::Unlimited; break;
            case 2: m_impl->frameMode = FrameMode::VSync;     break;
        }
        m_impl->pMainWindow->setFrameModeOnAllVisualizers(mode, m_impl->targetFps);
    });

    // Apply the initial frame mode to the render threads
    int initialMode = 0;
    switch (m_impl->frameMode)
    {
        case FrameMode::Limited:   initialMode = 0; break;
        case FrameMode::Unlimited: initialMode = 1; break;
        case FrameMode::VSync:     initialMode = 2; break;
    }
    m_impl->pMainWindow->setFrameModeOnAllVisualizers(initialMode, m_impl->targetFps);

    // -------------------------------------------------------------------------
    // Run Qt Event Loop
    // -------------------------------------------------------------------------
    // quitOnLastWindowClosed ends the loop when the main window (and any
    // floating docks) are gone; MainWindow::closeEvent quits explicitly so
    // floating visualizer windows cannot keep the app alive.
    int result = m_impl->pQtApp->exec();

    m_running = false;

    BasicLogger::logInfo("Event loop exited");

    return result;
}

void Application::shutdown()
{
    if (!m_initialized)
    {
        return;
    }

    BasicLogger::logInfo("Application::shutdown() starting...");

    m_running = false;

    // Cleanup in reverse order
    BasicLogger::logDebug("Destroying MainWindow...");
    m_impl->pMainWindow.reset();

    // Stop camera/video feeds only AFTER the window/GL teardown (S70):
    // an MF/D3D pipeline dying during the GL teardown jams
    // the GPU channel (the main thread hung in nvoglv64). The latch against
    // restarts is set since aboutToQuit; here the pipeline dies in an orderly way,
    // BEFORE ~QApplication disposes of the event queue (zombie findings S70).
    // Both multimedia services are torn down explicitly HERE, not via an
    // aboutToQuit lambda: the teardown position must be fixed and must not
    // depend on when a lazy singleton happened to be needed first
    // (lifecycle contract 6.1, docs/core-services/Bootstrap_Integration.md).
    BasicLogger::logDebug("Stopping video feeds...");
    auto& videoFeeds = lumi::services::LiveVideoFeed::instance();
    videoFeeds.shutDown();
    lumi::services::VideoFrameCache::instance().shutDown();

    // NO _Exit EMERGENCY EXIT ANYMORE (finding S71): `std::_Exit(0)` did
    // NOT end the process — reproduced on the test bench. ExitProcess has to
    // clear away all threads; if one is stuck in the graphics driver, that blocks
    // too. This is why the log had shown "forced process exit" since S70
    // and yet the app kept hanging (visual test by Patrik). The cause lies
    // elsewhere and is fixed: a separate thread for the multimedia side
    // prevented the process from ending — the LiveVideoFeed now works on the main thread
    // by default (see there, and lifecycle contract 6.6).

    m_impl->pInstance.reset();  // S101: release the lock, close the channel — before the QApplication

    BasicLogger::logDebug("Destroying QApplication...");
    m_impl->pQtApp.reset();

    m_initialized = false;
    BasicLogger::logInfo("Application::shutdown() complete");
}

void Application::requestQuit()
{
    BasicLogger::logInfo("Application::requestQuit() called");
    m_running = false;
}

// =============================================================================
// Frame Mode Configuration
// =============================================================================

void Application::setFrameMode(FrameMode mode)
{
    if (m_impl->frameMode != mode)
    {
        BasicLogger::logInfo("FrameMode changed: " + 
                             std::string(frameModeToString(m_impl->frameMode)) +
                             " -> " + frameModeToString(mode));
        m_impl->frameMode = mode;
        m_impl->updateTimerInterval();
    }
}

FrameMode Application::frameMode() const noexcept
{
    return m_impl->frameMode;
}

void Application::setTargetFps(int fps)
{
    // Clamp to valid range
    if (fps < 1)
    {
        fps = 1;
    }
    else if (fps > 1000)
    {
        fps = 1000;
    }

    if (m_impl->targetFps != fps)
    {
        BasicLogger::logInfo("Target FPS changed: " + 
                             std::to_string(m_impl->targetFps) +
                             " -> " + std::to_string(fps));
        m_impl->targetFps = fps;
        m_impl->updateFrameDuration();
    }
}

int Application::targetFps() const noexcept
{
    return m_impl->targetFps;
}

// =============================================================================
// Frame Statistics
// =============================================================================

double Application::currentFps() const noexcept
{
    return m_impl->currentFps;
}

uint64_t Application::frameCount() const noexcept
{
    return m_impl->frameCount;
}

// =============================================================================
// Application Info
// =============================================================================

const std::string& Application::name() const noexcept
{
    return m_impl->name;
}

const std::string& Application::version() const noexcept
{
    return m_impl->version;
}

bool Application::isInitialized() const noexcept
{
    return m_initialized;
}

bool Application::handedOver() const noexcept
{
    return m_impl->handedOver;
}

bool Application::isRunning() const noexcept
{
    return m_running;
}
