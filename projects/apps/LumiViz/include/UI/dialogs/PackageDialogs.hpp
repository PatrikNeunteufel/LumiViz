/**
 ****************************************************************************************
 * @file   PaketDialoge.hpp
 * @brief  Publish, Stufe P-A: die Dialoge **Publish <art>** und **Import package**
 *         (docs/core-services/Publish_Konzept.md §4b, §4c, §4d; Entscheide P7 a,
 *         P8 a, P6 a, Patrik S125)
 *
 * @details
 *  - `PublishDialog`: der Paketname, ein Baum des Inhalts (das Hauptding, die
 *    Zugehoerigen nach Art mit Herkunft und kuenftigem Namen, grau und
 *    eingeklappt das Mitgelieferte, in der Hinweisfarbe was fehlt), der Haken
 *    Include media files (bis Stufe P-B aus und grau), Save to, die Summe.
 *  - `ImportPaketDialog`: Kopf, Contents (wohin jede Datei kommt), Same names
 *    (je gleichem Namen eine Zeile mit Vergleich und der Wahl Keep both /
 *    Replace mine / Use mine, dazu All:), Notes, Save to (nur fuer einen
 *    Loop), der Haken Open after import.
 *
 * Seit Stufe 30i (FP2 a, FP3 a) die Wellenformen eingefrorener Clips: im Publish-Dialog
 * die Gruppe *Frozen clips* mit einer Zeile je Clip und der Haken *Include frozen clips*;
 * fehlende rechnen ab dem Oeffnen, **Publish** wartet darauf. Im Import-Dialog eine Zeile
 * in Contents, ein Hinweis und die Zahl in der Meldung.
 *
 * Die Regeln stehen in `paket/`; hier ist nur die Oberflaeche. Jeder Dialog
 * laesst sich ohne gezeigtes Fenster bedienen (`fuehreAus`).
 ****************************************************************************************
 */

#pragma once

#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"
#include "package/Import.hpp"
#include "package/Packing.hpp"
#include "package/Collector.hpp"

#include <QDialog>
#include <QTemporaryDir>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSettings;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class IAudioEngine;
class IEventBus;

namespace lumi::loop
{
class FreezeJob;
}

namespace lumi::ui
{

/// „loop", „instrument", „kit", „shape", „sample" — wie die Art in Titeln steht.
[[nodiscard]] QString packageKindWord(lumi::package::Art art);

/// Was Publish und Import fuer eingefrorene Clips brauchen (Stufe 30i): die Ausgaberate,
/// mit der Abdruecke gerechnet werden, und fuer Publish den Weg zum Dekodieren, wenn eine
/// Wellenform erst zu rechnen ist (FP1 a). `rate` 0 = ohne Wellenformen.
struct FreezeAudio
{
    int rate = 0;
    lumi::loop::Decoder decoder;
};
/// Wie das Loop-Panel: die Rate der Engine (ohne eine: 44100), dekodiert ueber sie.
[[nodiscard]] FreezeAudio freezeAudioOf(IAudioEngine* engine);

class PublishDialog : public QDialog
{
    Q_OBJECT

public:
    /// `fund` muss `ok` sein. `einstellungen` = nullptr: die der App. Mit `ton.rate` zeigt
    /// ein Loop seine eingefrorenen Clips und rechnet fehlende Wellenformen (FP1 a, FP2 a).
    explicit PublishDialog(lumi::package::FoundItem foundItem, QWidget* parent = nullptr, QSettings* settings = nullptr,
                           FreezeAudio tone = {});
    ~PublishDialog() override;

    [[nodiscard]] const lumi::package::FoundItem& foundItem() const { return m_foundItem; }
    [[nodiscard]] QTreeWidget* contentTree() const { return m_tree; }
    void setPackageName(const QString& fileName);
    void setTargetFolder(const QString& folder);
    [[nodiscard]] QString targetFolder() const;
    /// Der ganze Pfad des Pakets; endet immer auf `.lvdata`.
    [[nodiscard]] QString packageFile() const;
    /// Die Zeile unten links („8 files, 1.2 KB").
    [[nodiscard]] QString sum() const;

    /// Die Gruppe *Frozen clips* im Baum; nullptr = der Loop hat keine eingefrorenen Clips.
    [[nodiscard]] QTreeWidgetItem* frozenGroup() const { return m_frozenGroup; }
    /// Der Haken *Include frozen clips*; nullptr = keine eingefrorenen Clips.
    [[nodiscard]] QCheckBox* frozenCheckBox() const { return m_frozenCheckBox; }
    [[nodiscard]] const std::vector<lumi::package::FrozenPart>& frozenParts() const { return m_parts; }
    /// Rechnet noch eine Wellenform (bis die Uhr das Ende sieht)?
    [[nodiscard]] bool isComputing() const { return m_freeze != nullptr; }
    /// Hat **Publish** auf das Rechnen zu warten begonnen?
    [[nodiscard]] bool isWaiting() const { return m_isWaiting; }
    /// Fuer Tests: bis das Rechnen fertig ist, dann wie die Uhr (Zeilen, Summe, ein wartendes Publish).
    void waitForFreeze();

    /// Packen, ohne Rueckfrage und ohne Meldung, mit den Wellenformen, die vorliegen.
    /// Der Knopf **Publish** wartet erst auf das Rechnen, fragt, ob eine vorhandene Datei
    /// ersetzt werden soll, und meldet danach (ueber `fuehreDialogAus`).
    lumi::package::PackResult execute();

private:
    void buildTree();
    void fillFrozenRows();
    void updateSum();
    void checkFreeze();
    [[nodiscard]] bool includeFrozen() const;
    void publish();

    lumi::package::FoundItem m_foundItem;
    QSettings* m_settings = nullptr;
    FreezeAudio m_audio;
    QLineEdit* m_name = nullptr;
    QTreeWidget* m_tree = nullptr;
    QCheckBox* m_media = nullptr;
    QLineEdit* m_target = nullptr;
    QLabel* m_sum = nullptr;
    QPushButton* m_publish = nullptr;

    // Stufe 30i (FP2 a)
    std::optional<lumi::loop::Loop> m_loop;  ///< der gespeicherte, gerichtet — nur mit eingefrorenen Clips
    std::vector<lumi::package::FrozenPart> m_parts;
    std::vector<QString> m_computeTime;  ///< je Teil „3.2 s" oder leer
    QTreeWidgetItem* m_frozenGroup = nullptr;
    QCheckBox* m_frozenCheckBox = nullptr;
    std::unique_ptr<lumi::loop::FreezeJob> m_freeze;
    std::vector<lumi::loop::ClipPlace> m_freezePlaces;  ///< was der Auftrag rechnet
    QTimer* m_clock = nullptr;
    bool m_isWaiting = false;
};

class ImportPackageDialog : public QDialog
{
    Q_OBJECT

public:
    /// Oeffnet `datei` und haelt sie gegen den Benutzerordner. Laesst sie sich
    /// nicht lesen, ist `inhalt().ok` false und **Import** aus. `rate`: die Ausgaberate,
    /// mit der der Import Wellenformen prueft (FP3 a); 0 = keine ablegen.
    explicit ImportPackageDialog(const QString& file, QWidget* parent = nullptr, QSettings* settings = nullptr,
                               int rate = 0);

    /// Die Zeile der Meldung nach dem Import zu eingefrorenen Clips („Frozen clips: 2 of 3
    /// ready to play — 1 will be computed here"); leer = der Loop hat keine.
    [[nodiscard]] static QString frozenMessage(const lumi::package::PackageResult& result);

    [[nodiscard]] const lumi::package::PackageContent& content() const { return m_content; }
    [[nodiscard]] QTreeWidget* contentList() const { return m_contentList; }
    [[nodiscard]] QTreeWidget* sameNames() const { return m_sameNames; }
    /// Die Zeilen unter Notes, als Text.
    [[nodiscard]] QStringList hints() const;

    /// Die Wahl einer Zeile unter Same names (`pfad` wie in `PaketDatei`).
    void setChoice(const QString& filePath, lumi::core::databackup::Choice choice);
    [[nodiscard]] lumi::core::databackup::Choice choice(const QString& filePath) const;
    /// Das Menue **All:**.
    void setAll(lumi::core::databackup::Choice choice);
    /// Die Zeile unter Same names („Keep both renames 2 files; …").
    [[nodiscard]] QString sum() const;

    void setTarget(const QString& filePath);
    [[nodiscard]] QString target() const;
    void setOpenAfterImport(bool an);
    [[nodiscard]] bool openAfterImport() const;

    /// Importieren, ohne Meldung. Der Knopf **Import** ruft das, meldet und
    /// sendet danach `oeffnenVerlangt`, wenn der Haken sitzt.
    lumi::package::PackageResult execute();

signals:
    /// ▶ in Same names: die Datei anspielen — die eigene oder eine Kopie der
    /// aus dem Paket in einem Wegwerf-Ordner. `art` ist `paket::Art`.
    void auditionRequested(int art, const QString& file);
    /// Nach dem Import, wenn **Open … after import** sitzt: das Hauptding oeffnen.
    void openRequested(int art, const QString& file);

private:
    void buildHeader(QVBoxLayout* outer, const QString& file);
    void buildSameNames();
    void updateSum();
    void audition(const lumi::package::PackageFile& d, bool own);
    void importData();

    QString m_file;
    QSettings* m_settings = nullptr;
    int m_rate = 0;
    lumi::package::PackageContent m_content;
    QTreeWidget* m_contentList = nullptr;
    QTreeWidget* m_sameNames = nullptr;
    std::map<QString, QComboBox*> m_selection;  ///< je Pfad im Paket
    QComboBox* m_all = nullptr;
    QLabel* m_sum = nullptr;
    QStringList m_hints;
    QLineEdit* m_target = nullptr;
    QCheckBox* m_openAfterImport = nullptr;
    QPushButton* m_import = nullptr;
    std::unique_ptr<QTemporaryDir> m_preview;  ///< Kopien aus dem Paket zum Anspielen
};

/// Die Knoepfe **Publish...**: den Dialog fuer `datei` zeigen (nach einem
/// Fehler eine Meldung). `ton`: fuer die Wellenformen eingefrorener Clips (Stufe 30i).
void showPublish(QWidget* parent, const QString& file, const FreezeAudio& tone = {});
/// File → **Publish a file...**: nach einer Datei der Loop-Familie fragen, dann `zeigePublish`.
void showPublishFile(QWidget* parent, const FreezeAudio& tone = {});
/// **Publish...** in einem Fenster (Publish_Konzept.md §5e, von Claude gesetzt):
/// ohne eigene Datei (mitgeliefert, neu) eine Meldung; mit ungespeicherten
/// Aenderungen die Frage, ob die gespeicherte Fassung gehen soll — gibt es
/// `speichere`, bietet sie Speichern an. Dann `zeigePublish`.
void publishFromWindow(QWidget* parent, lumi::package::Art art, const QString& file, bool unsaved,
                               const std::function<QString()>& save = {}, const FreezeAudio& tone = {});
/// Eine `.lvdata` importieren: ein Paket im Dialog Import package, eine
/// Datensicherung im Dialog Import data (P2 a, P8 a). `datei` leer = erst fragen.
/// Mit `bus` spielen ▶ und das Oeffnen nach dem Import ueber das Panel Loop
/// (`PreviewSoundFileEvent`, `LoadLoopEvent`). `rate` wie bei `ImportPaketDialog`.
void showImportPackage(QWidget* parent, const QString& file = {}, IEventBus* bus = nullptr, int rate = 0);

}  // namespace lumi::ui
