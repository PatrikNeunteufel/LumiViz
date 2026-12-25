/**
 * @file ExportWindow.hpp
 * @brief Loop: the *Export audio* window (docs/audio/Spielweisen_Konzept.md §4.4,
 *        stage 30c; decisions WX2 a, WX6 a, WX9 a)
 *
 * Three states in one window (WX6 a): **before the export** *Clip*, *Contains*,
 * *File* with **Browse...**, *Format* (32-bit float, 24-bit, 16-bit with dither) and,
 * for the whole loop, *Ending* (Seamless loop, With tail) and *Passes*; **during the
 * export** "Preparing sounds… n / m", then "Rendering… n %", with **Cancel**;
 * **at the end** duration, tail, format and size, a line in the warning color if it
 * clipped, **Show in folder** and **Close**. Format, folder, Ending and Passes are
 * remembered (in the settings under `loop/export…`).
 *
 * An `ExportJob` does the work; the window polls it on each tick of a timer.
 * When closed it cancels and waits — the job ends before the window.
 */
#pragma once

#include "loop/ExportJob.hpp"

#include <QDialog>

#include <functional>
#include <memory>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTimer;
class QWidget;

namespace lumi::loop
{

class ExportWindow : public QDialog
{
    Q_OBJECT
public:
    /// `initialRequest` says what is exported (kind, loop, clip, offset, length, rate);
    /// the window selects file, format, Ending and Passes. `loopName` for the suggested
    /// file name, `clipText` for the *Clip* row.
    ExportWindow(ExportRequest initialRequest, QString loopName, QString clipText, Decoder decoder,
                  QWidget* parent = nullptr);
    ~ExportWindow() override;

    /// Start the export, like **Export** (for tests). false = no file given.
    bool start();
    /// Is an export running?
    [[nodiscard]] bool running() const { return m_job != nullptr && !m_job->finished(); }
    /// The result of the last export; empty while none has finished.
    [[nodiscard]] std::optional<ExportResult> exportResult() const { return m_result; }
    /// Wait until the export is done and show the status (for tests).
    void waitForEnd();

    /// What **Show in folder** does (default: open the folder in the file manager) — for tests.
    static void setFolderRevealerForTests(std::function<void(const QString& file)> pointer);

    /// The texts of the *Contains* row (WX6 a).
    [[nodiscard]] static QString containedText(const ExportRequest& request);

protected:
    void reject() override;

private:
    void build();
    void showSelection();
    void showStatus();
    void showEnd();
    void selectFile();
    void checkFile();
    [[nodiscard]] ExportRequest requestNow() const;
    void remember() const;

    ExportRequest m_template;
    QString m_loopName;
    QString m_clipText;
    Decoder m_decoder;
    std::unique_ptr<ExportJob> m_job;
    std::optional<ExportResult> m_result;

    QLabel* m_contained = nullptr;
    QLineEdit* m_file = nullptr;
    QPushButton* m_select = nullptr;
    QRadioButton* m_float = nullptr;
    QRadioButton* m_pcm24 = nullptr;
    QRadioButton* m_pcm16 = nullptr;
    QRadioButton* m_seamless = nullptr;
    QRadioButton* m_withTail = nullptr;
    QSpinBox* m_passes = nullptr;
    QWidget* m_selection = nullptr;           ///< everything that is selected before the export
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_status = nullptr;
    QLabel* m_warning = nullptr;
    QPushButton* m_export = nullptr;
    QPushButton* m_cancel = nullptr;
    QPushButton* m_folder = nullptr;
    QPushButton* m_close = nullptr;
    QTimer* m_clock = nullptr;
};

}  // namespace lumi::loop
