/**
 ****************************************************************************************
 * @file   BackupDialogs.hpp
 * @brief  Exporting and importing the user's own data — the three dialogs
 *         (docs/core-services/Datenablage_Konzept.md §4a, stage A4b; sketches
 *         approved, Patrik S114)
 *
 * @details
 * Settings → Panels → **User data**: **Export...** and **Import...**.
 *
 *  - `DataExportDialog` ("Export your data"): the areas of the user folder
 *    with checkbox and count, set apart below them Settings and Downloaded lyrics
 *    (off initially), the target path, a line with the total.
 *  - `DataImportDialog` ("Import data"): only the areas contained in the
 *    file, each with count and "n exist"; below them the rule for same
 *    names (D7 a).
 *  - `DataPerFileDialog`: the list opened by "Let me decide for each file"
 *    — for each same name the user's own and the imported file with
 *    checkbox, date and size.
 *
 * The rules themselves are in `core/Datensicherung`; only the UI is
 * here. Every dialog can be operated without a shown window
 * (`execute`) — the button calls the same and then shows the message.
 ****************************************************************************************
 */

#pragma once

#include "core/DataBackup.hpp"

#include <QDialog>

#include <map>
#include <vector>

class IEventBus;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QSettings;
class QTreeWidget;
class QTreeWidgetItem;

namespace lumi::ui
{

/// Size for the display: "812 B", "3 KB", "1.4 MB".
[[nodiscard]] QString sizeAsText(qint64 bytes);

class DataExportDialog : public QDialog
{
    Q_OBJECT

public:
    /// `settings` = nullptr: those of the app.
    explicit DataExportDialog(const QString& userFolder, QWidget* parent = nullptr,
                               QSettings* settings = nullptr);

    /// Set the checkbox of an area (`settings` = the settings).
    void setOn(const QString& id, bool on);
    [[nodiscard]] bool isOn(const QString& id) const;
    void setTarget(const QString& filePath);
    [[nodiscard]] QString target() const;
    /// What the dialog would export right now.
    [[nodiscard]] lumi::core::databackup::ExportSelection choice() const;

    /// Export, without a message. The **Export** button calls this and shows the result.
    lumi::core::databackup::ExportResult execute();

private:
    void updateSum();
    void selectTarget();
    void exportData();

    QString m_folder;
    QSettings* m_storedSettings = nullptr;
    std::map<QString, QCheckBox*> m_checkBoxes;  ///< per area
    std::map<QString, int> m_count;          ///< files per area
    QCheckBox* m_settings = nullptr;
    QLineEdit* m_target = nullptr;
    QLabel* m_sum = nullptr;
    QPushButton* m_export = nullptr;
};

class DataPerFileDialog : public QDialog
{
    Q_OBJECT

public:
    /// `areas`: only files with `State::NameTaken` appear.
    explicit DataPerFileDialog(const std::vector<lumi::core::databackup::ImportArea>& areas,
                                QWidget* parent = nullptr);

    /// Set the checkboxes of a row (`rel` as in `ImportFile`).
    void set(const QString& rel, bool mine, bool imported);
    /// All rows: only the user's own / only the imported one.
    void setAll(bool mine, bool imported);
    [[nodiscard]] int rows() const;
    /// Per file, what the checkboxes say. Both off = the user's own stays.
    [[nodiscard]] std::map<QString, lumi::core::databackup::Choice> choice() const;
    /// The line below the list ("Keeps 5 of yours, …").
    [[nodiscard]] QString sum() const;

private:
    void updateSum();

    QTreeWidget* m_list = nullptr;
    std::vector<QTreeWidgetItem*> m_rows;
    QLabel* m_sum = nullptr;
};

class DataImportDialog : public QDialog
{
    Q_OBJECT

public:
    /// Opens `file` and compares it with `userFolder`. If it cannot
    /// be read: `content().ok` is false, the dialog shows the message and
    /// **Import** is off. `settings` = nullptr: those of the app.
    DataImportDialog(const QString& file, const QString& userFolder, QWidget* parent = nullptr,
                      QSettings* settings = nullptr);

    [[nodiscard]] const lumi::core::databackup::Content& content() const { return m_content; }
    void setOn(const QString& id, bool on);
    [[nodiscard]] bool isOn(const QString& id) const;
    void setRule(lumi::core::databackup::Rule rule);
    [[nodiscard]] lumi::core::databackup::Rule rule() const;
    /// Only for `Rule::PerFile`: the choice otherwise provided by the list.
    void setPerFile(std::map<QString, lumi::core::databackup::Choice> choice) { m_perFile = std::move(choice); }
    /// How many names already exist — in the checked areas.
    [[nodiscard]] int takenCount() const;

    /// Import, without a list and without a message; also applies the settings
    /// if their checkbox is checked. With "Let me decide" the **Import** button
    /// opens the list first and shows the result afterwards.
    lumi::core::databackup::ImportResult execute();
    /// How many settings the last `execute` set.
    [[nodiscard]] int settingsApplied() const { return m_settingsApplied; }

private:
    void refresh();
    void importData();

    QString m_file;
    QString m_folder;
    QSettings* m_storedSettings = nullptr;
    lumi::core::databackup::Content m_content;
    std::map<QString, QCheckBox*> m_checkBoxes;
    QCheckBox* m_settings = nullptr;
    std::map<lumi::core::databackup::Rule, QRadioButton*> m_rules;
    std::map<QString, lumi::core::databackup::Choice> m_perFile;
    QLabel* m_hint = nullptr;
    QPushButton* m_import = nullptr;
    int m_settingsApplied = 0;
};

/// Settings → User data → **Import...**: ask for the file, show the dialog
/// — a package from Publish in the Import package dialog (with `bus`: ▶ and open; `rate`:
/// the output rate with which it checks waveforms of frozen clips, stage 30i).
void showDataImport(QWidget* parent, IEventBus* bus = nullptr, int rate = 0);
/// Settings → User data → **Export...**.
void showDataExport(QWidget* parent);

}  // namespace lumi::ui
