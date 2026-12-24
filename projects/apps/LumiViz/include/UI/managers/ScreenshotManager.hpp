/**
 ****************************************************************************************
 * @file   ScreenshotManager.hpp
 * @brief  Screenshots of the visual into one folder per program run
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * ## What is created here
 *
 * ```
 * <base>/2026-07-27_11-47-57/           <- one folder per program start
 *     Alien_Alloy_avs.png               <- the visual, file name = preset
 *     Alien_Alloy_avs.txt               <- absolute path of the preset
 *     fehler.log                        <- only if something went wrong in fullscreen
 * ```
 *
 * The base comes from `QSettings` (`screenshot/baseDir`); without a setting,
 * `asset/calibration/screenshot` is searched for next to the project (upward search as
 * for the preset icons), otherwise the images end up under *Pictures*.
 *
 * The folder is created **lazily**: a run without a screenshot leaves
 * no empty directories behind.
 *
 * ## Why asynchronous
 *
 * Only the render thread can capture (`glReadPixels` needs the GL context).
 * A request therefore only remembers WHAT is to be written along with the
 * image; writing happens when the image arrives (`onFrameCaptured`).
 *
 * ## Fullscreen rule (requirement Patrik, Session 52)
 *
 * No message window may appear in fullscreen — it tears the show
 * apart, and the dialog ends up behind the fullscreen window. Instead of the
 * dialog: a line in `errorText.log` **and** an automatic screenshot, so
 * that it can be traced afterwards what the preset looked like at that point. In the window
 * the dialog remains.
 ****************************************************************************************
 */

#pragma once

#include <QDateTime>
#include <QImage>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QStringList>

#include <functional>

class VisualizerWidget;

/**
 * @class ScreenshotManager
 * @brief Captures the visual and stores image, preset path and errors
 */
class ScreenshotManager : public QObject
{
    Q_OBJECT

public:
    /**
     * @param startedAt start time of the program — names the folder of the run
     */
    explicit ScreenshotManager(const QDateTime& startedAt, QObject* parent = nullptr);

    // =========================================================================
    // Pure rules (static, checkable without a window)
    // =========================================================================

    /// @brief Folder name of a run: `2026-07-27_11-47-57` (sorts itself).
    [[nodiscard]] static QString sessionFolderName(const QDateTime& startedAt);

    /**
     * @brief Base name of the files from the preset path.
     *
     * The extension is kept as `_avs`/`_lvfx`: `.avs` and its
     * `.lvfx` twin share the base name, and without the extension the
     * twin overwrote the screenshot of the original (finding Session 45). Without a
     * preset (own chain) `visual`.
     */
    [[nodiscard]] static QString shotBaseName(const QString& presetPath);

    /**
     * @brief First free name of the series `base`, `base_2`, `base_3`, …
     * @param exists check "does it exist already" — a set in the test, otherwise QFile
     *
     * A preset is captured several times while calibrating; silent
     * overwriting would be exactly the opposite of what the folder is for.
     */
    [[nodiscard]] static QString uniqueBaseName(
        const QString& base, const std::function<bool(const QString&)>& exists);

    // =========================================================================
    // Operation
    // =========================================================================

    /// @brief Attach to the visual whose images are captured.
    void attach(VisualizerWidget* widget);

    /// @brief Remember the preset whose name/path goes into the store (empty = own chain).
    void setCurrentPreset(const QString& absolutePath);
    [[nodiscard]] QString currentPreset() const { return m_presetPath; }

    /// @brief Request a screenshot (hotkey). The image arrives one frame later.
    void requestShot();

    /**
     * @brief Record a problem instead of displaying it (fullscreen).
     * @param context where it came from, e.g. "Import AVS Preset"
     * @param problems the message lines
     *
     * Writes to `errorText.log` and additionally triggers a screenshot.
     */
    void reportProblem(const QString& context, const QStringList& problems);

    /// @brief Folder of this run; creates it on the first call (empty = not possible).
    [[nodiscard]] QString sessionDir();

Q_SIGNALS:
    /// @brief Stored file (for the status bar) or failure.
    void shotWritten(const QString& filePath);
    void shotFailed(const QString& reason);

private Q_SLOTS:
    void onFrameCaptured(const QImage& image);

private:
    /// What belongs to the requested image.
    struct Pending
    {
        QString presetPath;  ///< Status at the time of the request
    };

    [[nodiscard]] static QString resolveBaseDir();

    QDateTime m_startedAt;
    QString m_sessionDir;   ///< empty as long as nothing has been created
    QString m_presetPath;
    QQueue<Pending> m_pending;
    VisualizerWidget* m_widget = nullptr;
};
