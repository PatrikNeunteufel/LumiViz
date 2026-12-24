/**
 ****************************************************************************************
 * @file   DatensicherungDialoge.hpp
 * @brief  Die eigenen Daten exportieren und importieren — die drei Dialoge
 *         (docs/core-services/Datenablage_Konzept.md §4a, Stufe A4b; Skizzen
 *         gebilligt, Patrik S114)
 *
 * @details
 * Settings → Panels → **User data**: **Export...** und **Import...**.
 *
 *  - `DatenExportDialog` („Export your data"): die Bereiche des Benutzerordners
 *    mit Haken und Zahl, abgesetzt darunter Settings und Downloaded lyrics
 *    (anfangs aus), der Zielpfad, eine Zeile mit der Summe.
 *  - `DatenImportDialog` („Import data"): nur die Bereiche, die in der Datei
 *    stecken, je mit Zahl und „n exist"; darunter die Regel fuer gleiche
 *    Namen (D7 a).
 *  - `DatenJeDateiDialog`: die Liste, die „Let me decide for each file"
 *    oeffnet — je gleichem Namen die eigene und die importierte Datei mit
 *    Haken, Datum und Groesse.
 *
 * Die Regeln selbst stehen in `core/Datensicherung`; hier ist nur die
 * Oberflaeche. Jeder Dialog laesst sich ohne gezeigtes Fenster bedienen
 * (`fuehreAus`) — der Knopf ruft dasselbe und zeigt danach die Meldung.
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

/// Groesse fuer die Anzeige: „812 B", „3 KB", „1.4 MB".
[[nodiscard]] QString sizeAsText(qint64 bytes);

class DataExportDialog : public QDialog
{
    Q_OBJECT

public:
    /// `einstellungen` = nullptr: die der App.
    explicit DataExportDialog(const QString& userFolder, QWidget* parent = nullptr,
                               QSettings* settings = nullptr);

    /// Den Haken eines Bereichs setzen (`settings` = die Einstellungen).
    void setOn(const QString& id, bool an);
    [[nodiscard]] bool isOn(const QString& id) const;
    void setTarget(const QString& filePath);
    [[nodiscard]] QString target() const;
    /// Was der Dialog gerade exportieren wuerde.
    [[nodiscard]] lumi::core::databackup::ExportSelection choice() const;

    /// Exportieren, ohne Meldung. Der Knopf **Export** ruft das und zeigt das Ergebnis.
    lumi::core::databackup::ExportResult execute();

private:
    void updateSum();
    void selectTarget();
    void exportData();

    QString m_folder;
    QSettings* m_storedSettings = nullptr;
    std::map<QString, QCheckBox*> m_checkBoxes;  ///< je Bereich
    std::map<QString, int> m_count;          ///< Dateien je Bereich
    QCheckBox* m_settings = nullptr;
    QLineEdit* m_target = nullptr;
    QLabel* m_sum = nullptr;
    QPushButton* m_export = nullptr;
};

class DataPerFileDialog : public QDialog
{
    Q_OBJECT

public:
    /// `bereiche`: nur Dateien mit `Zustand::NameVergeben` erscheinen.
    explicit DataPerFileDialog(const std::vector<lumi::core::databackup::ImportArea>& areas,
                                QWidget* parent = nullptr);

    /// Die Haken einer Zeile setzen (`rel` wie in `ImportDatei`).
    void set(const QString& rel, bool mine, bool imported);
    /// Alle Zeilen: nur die eigene / nur die importierte.
    void setAll(bool mine, bool imported);
    [[nodiscard]] int rows() const;
    /// Je Datei, was die Haken sagen. Beide aus = die eigene bleibt.
    [[nodiscard]] std::map<QString, lumi::core::databackup::Choice> choice() const;
    /// Die Zeile unter der Liste („Keeps 5 of yours, …").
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
    /// Oeffnet `datei` und haelt sie gegen `benutzerOrdner`. Laesst sie sich
    /// nicht lesen: `inhalt().ok` ist false, der Dialog zeigt die Meldung und
    /// **Import** ist aus. `einstellungen` = nullptr: die der App.
    DataImportDialog(const QString& file, const QString& userFolder, QWidget* parent = nullptr,
                      QSettings* settings = nullptr);

    [[nodiscard]] const lumi::core::databackup::Content& content() const { return m_content; }
    void setOn(const QString& id, bool an);
    [[nodiscard]] bool isOn(const QString& id) const;
    void setRule(lumi::core::databackup::Rule rule);
    [[nodiscard]] lumi::core::databackup::Rule rule() const;
    /// Nur fuer `Regel::JeDatei`: die Wahl, die sonst die Liste liefert.
    void setPerFile(std::map<QString, lumi::core::databackup::Choice> choice) { m_perFile = std::move(choice); }
    /// So viele Namen gibt es schon — in den angehakten Bereichen.
    [[nodiscard]] int takenCount() const;

    /// Importieren, ohne Liste und ohne Meldung; setzt auch die Einstellungen,
    /// wenn ihr Haken sitzt. Der Knopf **Import** oeffnet bei „Let me decide"
    /// vorher die Liste und zeigt danach das Ergebnis.
    lumi::core::databackup::ImportResult execute();
    /// So viele Einstellungen hat der letzte `fuehreAus` gesetzt.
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

/// Settings → User data → **Import...**: nach der Datei fragen, den Dialog zeigen
/// — ein Paket aus Publish im Dialog Import package (mit `bus`: ▶ und Oeffnen; `rate`:
/// die Ausgaberate, mit der es Wellenformen eingefrorener Clips prueft, Stufe 30i).
void showDataImport(QWidget* parent, IEventBus* bus = nullptr, int rate = 0);
/// Settings → User data → **Export...**.
void showDataExport(QWidget* parent);

}  // namespace lumi::ui
