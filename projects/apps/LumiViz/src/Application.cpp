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
#include "AppInfo.hpp"  // Name/Version aus Solution.json (S73)
#include "UI/MainWindow.hpp"
#include "UI/StartDatei.hpp"       // `LumiViz.exe <datei>` (S101)
#include "core/SingleInstance.hpp"  // eine laufende App je Exe (S101)
#include "sichttest/Connection.hpp"  // Composer-Naht N20: `--testing` bei laufender App
#include "core/GpuInfo.hpp"
#include "core/GpuPreference.hpp"
#include "services/LiveVideoFeed.hpp"    // Feed-Stopp nach GL-Abbau (S70)
#include "services/VideoFrameCache.hpp"  // Decoder-Thread-Abbau (S71)
#include "visualizers/modules/ColorGradientModule.hpp"
#include "visualizers/modules/processing/SmoothingModule.hpp"
#include "visualizers/modules/source/AudioSourceModule.hpp"

// Qt includes
#include <QApplication>
#include <QLockFile>    // Composer-Naht N20
#include <QMessageBox>  // Composer-Naht N20
#include <QSettings>  // Uebernahme der MyViz-Einstellungen (S73)
#include <QDir>
#include <QStandardPaths>

#include "visualizers/MultiEffectVisualizer.hpp"  // Ablage der Karaoke-Ebene (KE2)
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
 * @brief Uebernimmt die Einstellungen aus der MyViz-Zeit (S73, einmalig).
 *
 * Vor der Umbenennung lagen sie unter Organisation „MyViz Project" /
 * Anwendung „MyViz"; jetzt unter „LumiViz Project" / „LumiViz". Ohne
 * Uebernahme waere alles scheinbar verloren: Fensteranordnung, Hotkeys,
 * GPU-Wahl, zuletzt geladenes Preset.
 *
 * Kopiert wird NUR, wenn am neuen Ort noch nichts steht — ein zweiter Lauf
 * darf spaetere Aenderungen nicht mit alten Werten ueberschreiben. Die alten
 * Werte bleiben liegen (kein Loeschen): faellt jemand auf eine aeltere
 * Fassung zurueck, findet er sie unveraendert vor.
 */
void migriereAlteEinstellungen()
{
    QSettings neu;
    if (!neu.allKeys().isEmpty()) return;  // schon eingerichtet — nichts tun

    QSettings alt(QStringLiteral("MyViz Project"), QStringLiteral("MyViz"));
    const QStringList schluessel = alt.allKeys();
    if (schluessel.isEmpty()) return;  // Neuinstallation — nichts zu holen

    for (const QString& k : schluessel)
    {
        neu.setValue(k, alt.value(k));
    }
    neu.sync();

    BasicLogger::logInfo("Einstellungen aus der MyViz-Zeit uebernommen: " +
                         std::to_string(schluessel.size()) + " Schluessel");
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
    // Name und Version kommen aus Solution.json (S73) — siehe AppInfo.hpp.
    // NICHT wieder hart eintragen: genau hier stand vorher eine zweite,
    // nie nachgezogene Version.
    std::string name{lumi::appName().toStdString()};
    std::string version{lumi::appVersion().toStdString()};
    std::vector<std::string> args;

    // -------------------------------------------------------------------------
    // Qt Objects
    // -------------------------------------------------------------------------
    std::unique_ptr<QApplication> pQtApp;
    std::unique_ptr<MainWindow> pMainWindow;
    QTimer* pFrameTimer{nullptr};  // Owned by QApplication (parent-child)
    /// S101: Sperre und Kanal der einen laufenden App; leer mit `--new-instance`
    std::unique_ptr<lumi::core::EinzelInstanz> pInstanz;
    bool handedOver{false};  ///< S101: dieser Start hat an die laufende App abgegeben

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

    // -------------------------------------------------------------------------
    // Eine laufende App je Exe (S101, Entscheide Patrik X1: a, X1b: a)
    // -------------------------------------------------------------------------
    // Laeuft diese Exe schon, bekommt sie die Datei dieses Starts (etwa vom
    // Doppelklick im Explorer) und holt ihr Fenster nach vorn; dieser Start
    // endet hier. VOR allem, was Einstellungen, Ton oder das Fenster anfasst.
    // `--new-instance` startet bewusst eine weitere App.
    {
        const QStringList argumente = QCoreApplication::arguments();
        if (lumi::core::EinzelInstanz::neueInstanzVerlangt(argumente))
        {
            BasicLogger::logInfo("Single instance: --new-instance given, starting a further app");
        }
        else
        {
            const QString name =
                lumi::core::EinzelInstanz::nameFuer(QCoreApplication::applicationFilePath());
            // Composer-Naht N20 (docs/ui/Composer_Konzept.md §12.2; Entscheid
            // Patrik LV-5: a): mit `--testing` gibt dieser Start nichts an eine
            // laufende App ab — sie haette die Sichttest-Steuerung nicht
            // geladen. Er sagt es und endet mit Rueckgabe 1.
            if (lumi::sichttest::verlangt(argumente))
            {
                QLockFile probe(lumi::core::EinzelInstanz::sperrDatei(name));
                probe.setStaleLockTime(0);  // verwaist = der Prozess lebt nicht mehr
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
            m_impl->pInstanz = std::make_unique<lumi::core::EinzelInstanz>();
            const QString datei = lumi::ui::startdatei::ausArgumenten(argumente);
            switch (m_impl->pInstanz->starte(name, datei))
            {
                case lumi::core::EinzelInstanz::Rolle::Uebergeben:
                    BasicLogger::logInfo("Single instance: LumiViz is already running — handed over" +
                                         (datei.isEmpty() ? std::string(" (no file)")
                                                          : ": " + datei.toStdString()));
                    m_impl->pInstanz.reset();
                    m_impl->handedOver = true;
                    return false;
                case lumi::core::EinzelInstanz::Rolle::Allein:
                    BasicLogger::logWarning("Single instance: another LumiViz holds the lock but did "
                                            "not answer — starting on its own");
                    break;
                case lumi::core::EinzelInstanz::Rolle::Erste:
                    break;
            }
        }
    }

    // Einstellungen aus der MyViz-Zeit uebernehmen (S73, einmalig).
    //
    // Organisation und Anwendungsname bilden den QSettings-Pfad. Mit der
    // Umbenennung MyViz -> LumiViz zeigt er woandershin, und ohne diesen
    // Schritt stuende jeder bestehende Nutzer vor einer nackten App:
    // Fensteranordnung, Hotkeys, GPU-Wahl, zuletzt geladenes Preset — alles
    // scheinbar weg, obwohl es nur nebenan liegt.
    migriereAlteEinstellungen();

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

    // Karaoke-Ebene (KE2): die laufende Ebene des Benutzers; benannte
    // Karaoke-Presets (.lvkar) liegen im selben Ordner
    MultiEffectVisualizer::setKaraokeAblage(appData + QStringLiteral("/karaoke/current.lvkar"));
    // Mischart/Staerke der Ebene aus den Einstellungen bis S88 einmal in die
    // Ablage uebernehmen — VOR dem Fenster, dessen Visualizer sie laedt
    if (MultiEffectVisualizer::uebernehmeAlteKaraokeMischung())
        BasicLogger::logInfo("Karaoke: blend settings moved into the karaoke layer file");

    // -------------------------------------------------------------------------
    // Create MainWindow (this creates the OpenGL context)
    // -------------------------------------------------------------------------
    // NOTE: Visualizers are registered automatically via lazy-init when
    // VisualizerRegistry::instance() is first accessed (in VisualizerAutoReg.cpp)
    BasicLogger::logDebug("Creating MainWindow...");
    m_impl->pMainWindow = std::make_unique<MainWindow>();
    m_impl->pMainWindow->show();

    // S101: gibt ein weiterer Start seine Datei ab, oeffnet sie das Hauptfenster
    if (m_impl->pInstanz != nullptr)
        QObject::connect(m_impl->pInstanz.get(), &lumi::core::EinzelInstanz::dateiUebergeben,
                         m_impl->pMainWindow.get(), &MainWindow::oeffneUebergebeneDatei);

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

    // Kamera-/Video-Feeds ERST NACH dem Fenster-/GL-Abbau stoppen (S70):
    // eine sterbende MF-/D3D-Pipeline waehrend des GL-Teardowns verklemmt
    // den GPU-Kanal (Haupt-Thread hing in nvoglv64). Der Riegel gegen
    // Neustarts sitzt seit aboutToQuit; hier stirbt die Pipeline geordnet,
    // BEVOR ~QApplication die Event-Queue entsorgt (Zombie-Befunde S70).
    // Beide Multimedia-Dienste werden HIER explizit abgebaut, nicht per
    // aboutToQuit-Lambda: die Abbau-Position muss festliegen und darf nicht
    // davon abhaengen, wann ein lazy Singleton zufaellig zuerst gebraucht
    // wurde (Lebenszyklus-Vertrag 6.1, docs/core-services/Bootstrap_Integration.md).
    BasicLogger::logDebug("Stopping video feeds...");
    auto& videoFeeds = lumi::services::LiveVideoFeed::instance();
    videoFeeds.herunterfahren();
    lumi::services::VideoFrameCache::instance().herunterfahren();

    // KEIN _Exit-NOTAUSGANG MEHR (Befund S71): `std::_Exit(0)` hat den
    // Prozess NICHT beendet — am Pruefstand reproduziert. ExitProcess muss
    // alle Threads abraeumen; steckt einer im Grafiktreiber, blockiert auch
    // das. Deshalb erschien im Log seit S70 zwar „erzwungenes Prozessende",
    // und die App hing trotzdem weiter (Sichttest Patrik). Die Ursache liegt
    // woanders und ist behoben: ein eigener Thread fuer die Multimedia-Seite
    // verhinderte das Prozessende — der LiveVideoFeed arbeitet jetzt per
    // Vorgabe auf dem Main-Thread (s. dort, sowie Lebenszyklus-Vertrag 6.6).

    m_impl->pInstanz.reset();  // S101: Sperre frei, Kanal zu — vor der QApplication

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
