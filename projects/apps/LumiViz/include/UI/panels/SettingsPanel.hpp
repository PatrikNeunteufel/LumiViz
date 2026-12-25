/**
 ****************************************************************************************
 * @file   SettingsPanel.hpp
 * @brief  Application settings panel (Audio, Performance)
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 *
 * @details
 * ## SettingsPanel
 *
 * Provides global application settings:
 * - Audio device selection and configuration
 * - Performance settings (frame mode, VSync)
 *
 * ## Tabs
 *
 * 1. **Audio** - Device, buffer size, sample rate
 * 2. **Performance** - Frame mode, target FPS, VSync
 * 3. **Panels** - panel housekeeping (reset Import Browser start folder)
 * 4. **Editor** - Beautify format of the script editors (QSettings block
 *    "editor/...", read by EelScriptEditing::formatOptionsFromSettings, S69)
 * 5. **Camera** - Test recordings (S70): record short camera clips in the
 *    user's local folder — deterministic camera stand-ins of the videoSource
 *    node; the recording is at the same time the camera approval of the app run
 * 6. **Hotkeys** - Hotkey editor
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include <vector>

class QTabWidget;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QCheckBox;
class QPushButton;
class QLabel;
class QListWidget;
class QCamera;
class QMediaCaptureSession;
class QMediaRecorder;

/**
 * @class SettingsPanel
 * @brief Panel for global application settings
 */
class SettingsPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit SettingsPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~SettingsPanel() override = default;

    [[nodiscard]] int preferredArea() const override;

protected:
    void onActivate() override;
    void onDeactivate() override;

private Q_SLOTS:
    void onAudioDeviceChanged(int index);
    void onFrameModeChanged(int index);
    /// Writes the Windows GPU preference (core/GpuPreference) and restarts the
    /// app IMMEDIATELY — the entry only takes effect at the next process start.
    void onGpuPreferenceChanged(int index);
    /// Stores the language of the interface (core/Language) and offers the restart
    /// it takes to see it.
    void onLanguageChanged(int index);
    void onTargetFpsChanged(int value);
    void onVSyncChanged(bool checked);
    void onResetImportBrowserDir();
    /// Opens the user data folder (AppDataLocation) in the file manager.
    void onOpenAppDataDir();
    /// The search folders for images and textures of imported presets
    /// (`import/searchDirs`, core/SearchFolders.hpp; a single folder until
    /// S116): add one, remove or move the selected one.
    void onAddSearchDir();
    void onRemoveSearchDir();
    void onMoveSearchDir(int direction);
    /// Show the list from the settings; `select` is selected afterwards.
    void fillSearchFolders(int select = -1);

private:
    void setupUI();
    void setupConnections();
    void subscribeToEvents();
    void unsubscribeFromEvents();
    void populateAudioDevices();

    QWidget* createAudioTab();
    QWidget* createPerformanceTab();
    QWidget* createPanelsTab();
    /// Beautify format of the script editors (Offene_Punkte §7, S69):
    /// indent width, operator spacing, blank line clamp ("editor/*").
    QWidget* createEditorTab();
    /// Camera test recordings (S70): device selection + recording into the
    /// user-local folder (LiveVideoFeed::testRecordingsFolder) + list.
    QWidget* createCameraTab();
    /// Refills the camera device list (enumerating does NOT open any camera).
    void updateCamDevices();
    /// Refills the list of existing test recordings.
    void updateTestRecordingList();
    /// Starts the test recording — THE explicit user action that also
    /// grants the camera approval of this app run (LiveVideoFeed).
    void startTestRecording();
    /**
     * @brief Finishes the recording, cleans up the camera objects, refreshes the list
     * @param synced destroy objects IMMEDIATELY instead of via deleteLater
     *
     * The normal path (`synced = false`) must use deleteLater: the call comes
     * from a signal of the recorder, a direct delete would delete the sender in
     * the middle of the emission. On shutdown, however, there is no event loop
     * left to execute deleteLater — the objects would otherwise only die when
     * ~QApplication disposes of the event queue, or via the parent destructor in
     * the middle of the window teardown (zombie class, finding S71). That is why
     * the aboutToQuit hook cleans up with `synced = true`.
     */
    void finishTestRecording(bool synced = false);
    /// Hotkey editor (docs/ui/Hotkey_Konzept.md §6): table per category with
    /// recording field, collision/reservation check and reset.
    QWidget* createHotkeyTab();
    /// The language of the interface: German or English.
    QWidget* createLanguageTab();

    // UI Elements
    QTabWidget* m_pTabWidget = nullptr;

    // Audio Tab
    QComboBox* m_pAudioDeviceCombo = nullptr;
    QSpinBox* m_pBufferSizeSpinBox = nullptr;
    QSpinBox* m_pSampleRateSpinBox = nullptr;

    // Performance Tab
    QComboBox* m_pFrameModeCombo = nullptr;
    QSpinBox* m_pTargetFpsSpinBox = nullptr;
    QCheckBox* m_pVSyncCheckBox = nullptr;
    /// GPU preference (automatic/power saving/high performance) — the value lives in
    /// the Windows registry (SSOT), a change triggers the restart.
    QComboBox* m_pGpuPreferenceCombo = nullptr;
    QLabel* m_pActiveGpuLabel = nullptr;

    // Panels Tab
    QPushButton* m_pResetImportDirButton = nullptr;
    QPushButton* m_pOpenAppDataButton = nullptr;
    /// Export and import of the user's own data (UI/dialogs/BackupDialogs.hpp, S114)
    QPushButton* m_pExportDataButton = nullptr;
    QPushButton* m_pImportDataButton = nullptr;
    /// Bundled data from the project folder first (core/Bundled.hpp,
    /// S114) — nullptr outside the development tree: the row is then missing.
    QCheckBox* m_pBundledFromProjectCheckBox = nullptr;
    QListWidget* m_pSearchDirList = nullptr;      ///< the search folders, in the order of the search
    QPushButton* m_pSearchDirAddButton = nullptr;
    QPushButton* m_pSearchDirRemoveButton = nullptr;
    QPushButton* m_pSearchDirUpButton = nullptr;
    QPushButton* m_pSearchDirDownButton = nullptr;
    /// AVS import: render scale divisor of the automatically inserted node
    /// (QSettings "import/avsRenderScaleDivisor", 1 = neutral — S47)
    QSpinBox* m_pAvsRenderScaleSpinBox = nullptr;
    /// MilkDrop: app default for the buffer change on a preset swap (S66;
    /// QSettings "milkdrop/bufferChange" + "milkdrop/bufferFadingPercent" —
    /// applies to nodes with the setting "App setting")
    QComboBox* m_pMilkBufferChangeCombo = nullptr;
    QSpinBox* m_pMilkBufferFadingSpinBox = nullptr;
    QDoubleSpinBox* m_pMilkBufferFadeOutSpinBox = nullptr;
    QCheckBox* m_pMilkViewFadeCheckBox = nullptr;

    // Editor Tab (Beautify-Format, S69)
    QSpinBox* m_pEditorIndentSpinBox = nullptr;
    QCheckBox* m_pEditorOpSpacesCheckBox = nullptr;
    QSpinBox* m_pEditorMaxBlankSpinBox = nullptr;

    // Camera tab (test recordings, S70)
    QComboBox* m_pCamDeviceCombo = nullptr;
    QSpinBox* m_pCamDurationSpin = nullptr;      ///< Recording duration in seconds
    QPushButton* m_pCamRecordingButton = nullptr;
    QLabel* m_pCamStatusLabel = nullptr;
    QListWidget* m_pCamList = nullptr;       ///< existing test recordings
    /// Recording objects — only set while a recording is running
    /// (QObject children of the panel; deleteLater when finishing).
    QCamera* m_pCamera = nullptr;
    QMediaCaptureSession* m_pCamSession = nullptr;
    QMediaRecorder* m_pCamRecorder = nullptr;

    // Hotkeys Tab
    QLabel* m_pHotkeyStatusLabel = nullptr;

    // State
    bool m_isUpdating = false;
};
