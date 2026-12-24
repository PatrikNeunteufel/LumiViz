/**
 * @file ExportFenster.hpp
 * @brief Loop: das Fenster *Export audio* (docs/audio/Spielweisen_Konzept.md §4.4,
 *        Stufe 30c; Entscheide WX2 a, WX6 a, WX9 a)
 *
 * Drei Zustaende in einem Fenster (WX6 a): **vor dem Export** *Clip*, *Contains*,
 * *File* mit **Browse...**, *Format* (32-bit float, 24-bit, 16-bit mit Dither) und
 * beim ganzen Loop *Ending* (Seamless loop, With tail) und *Passes*; **beim
 * Export** „Preparing sounds… n / m“, dann „Rendering… n %“, mit **Cancel**;
 * **am Ende** Dauer, Nachklang, Format und Groesse, eine Zeile in Warnfarbe bei
 * Kappung, **Show in folder** und **Close**. Gemerkt werden Format, Ordner,
 * Ending und Passes (in den Einstellungen unter `loop/export…`).
 *
 * Die Arbeit tut ein `ExportAuftrag`; das Fenster fragt ihn je Takt einer Uhr ab.
 * Geschlossen bricht es ab und wartet — der Auftrag endet vor dem Fenster.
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
    /// `vorlage` sagt, was exportiert wird (Art, Loop, Clip, Versatz, Laenge, Rate);
    /// Datei, Format, Ending und Passes waehlt das Fenster. `loopName` fuer den Vorschlag
    /// des Dateinamens, `clipText` fuer die Zeile *Clip*.
    ExportWindow(ExportRequest initialRequest, QString loopName, QString clipText, Decoder decoder,
                  QWidget* parent = nullptr);
    ~ExportWindow() override;

    /// Den Export beginnen, wie **Export** (fuer Tests). false = keine Datei angegeben.
    bool start();
    /// Laeuft ein Export?
    [[nodiscard]] bool running() const { return m_job != nullptr && !m_job->finished(); }
    /// Das Ergebnis des letzten Exports; leer, solange keiner fertig ist.
    [[nodiscard]] std::optional<ExportResult> exportResult() const { return m_result; }
    /// Warten, bis der Export fertig ist, und den Stand zeigen (fuer Tests).
    void waitForEnd();

    /// Was **Show in folder** tut (Vorgabe: den Ordner im Dateimanager oeffnen) — fuer Tests.
    static void setFolderRevealerForTests(std::function<void(const QString& file)> pointer);

    /// Die Texte der Zeile *Contains* (WX6 a).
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
    QWidget* m_selection = nullptr;           ///< alles, was vor dem Export gewaehlt wird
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
