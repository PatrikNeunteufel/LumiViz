/**
 ****************************************************************************************
 * @file   PackageDialogs.hpp
 * @brief  Publish, stage P-A: the dialogs **Publish <kind>** and **Import package**
 *         (docs/core-services/Publish_Konzept.md §4b, §4c, §4d; decisions P7 a,
 *         P8 a, P6 a, Patrik S125)
 *
 * @details
 *  - `PublishDialog`: the package name, a tree of the content (the main item, the
 *    related ones by kind with origin and future name, gray and
 *    collapsed what is bundled, in the hint color what is missing), the checkbox
 *    Include media files (off and gray until stage P-B), Save to, the total.
 *  - `ImportPackageDialog`: header, Contents (where each file goes), Same names
 *    (one row per same name with comparison and the choice Keep both /
 *    Replace mine / Use mine, plus All:), Notes, Save to (only for a
 *    loop), the checkbox Open after import.
 *
 * Since stage 30i (FP2 a, FP3 a) the waveforms of frozen clips: in the Publish dialog
 * the group *Frozen clips* with one row per clip and the checkbox *Include frozen clips*;
 * missing ones are computed from opening on, **Publish** waits for them. In the import dialog a row
 * in Contents, a hint and the number in the message.
 *
 * The rules are in `package/`; only the UI is here. Every dialog
 * can be operated without a shown window (`execute`).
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

/// "loop", "instrument", "kit", "shape", "sample" — how the kind appears in titles.
[[nodiscard]] QString packageKindWord(lumi::package::Kind kind);

/// What Publish and Import need for frozen clips (stage 30i): the output rate
/// with which fingerprints are computed, and for Publish the path for decoding when a
/// waveform still has to be computed (FP1 a). `rate` 0 = without waveforms.
struct FreezeAudio
{
    int rate = 0;
    lumi::loop::Decoder decoder;
};
/// Like the Loop panel: the rate of the engine (without one: 44100), decoded via it.
[[nodiscard]] FreezeAudio freezeAudioOf(IAudioEngine* engine);

class PublishDialog : public QDialog
{
    Q_OBJECT

public:
    /// `foundItem` must be `ok`. `settings` = nullptr: those of the app. With `tone.rate`
    /// a loop shows its frozen clips and computes missing waveforms (FP1 a, FP2 a).
    explicit PublishDialog(lumi::package::FoundItem foundItem, QWidget* parent = nullptr, QSettings* settings = nullptr,
                           FreezeAudio tone = {});
    ~PublishDialog() override;

    [[nodiscard]] const lumi::package::FoundItem& foundItem() const { return m_foundItem; }
    [[nodiscard]] QTreeWidget* contentTree() const { return m_tree; }
    void setPackageName(const QString& fileName);
    void setTargetFolder(const QString& folder);
    [[nodiscard]] QString targetFolder() const;
    /// The whole path of the package; always ends in `.lvdata`.
    [[nodiscard]] QString packageFile() const;
    /// The line at the bottom left ("8 files, 1.2 KB").
    [[nodiscard]] QString sum() const;

    /// The group *Frozen clips* in the tree; nullptr = the loop has no frozen clips.
    [[nodiscard]] QTreeWidgetItem* frozenGroup() const { return m_frozenGroup; }
    /// The checkbox *Include frozen clips*; nullptr = no frozen clips.
    [[nodiscard]] QCheckBox* frozenCheckBox() const { return m_frozenCheckBox; }
    [[nodiscard]] const std::vector<lumi::package::FrozenPart>& frozenParts() const { return m_parts; }
    /// Is a waveform still being computed (until the clock sees the end)?
    [[nodiscard]] bool isComputing() const { return m_freeze != nullptr; }
    /// Has **Publish** started waiting for the computation?
    [[nodiscard]] bool isWaiting() const { return m_isWaiting; }
    /// For tests: until the computation is done, then like the clock (rows, total, a waiting Publish).
    void waitForFreeze();

    /// Pack, without confirmation and without a message, with the waveforms that exist.
    /// The **Publish** button first waits for the computation, asks whether an existing file
    /// should be replaced, and reports afterwards (via `executeDialog`).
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

    // Stage 30i (FP2 a)
    std::optional<lumi::loop::Loop> m_loop;  ///< the saved one, sanitized — only with frozen clips
    std::vector<lumi::package::FrozenPart> m_parts;
    std::vector<QString> m_computeTime;  ///< per part "3.2 s" or empty
    QTreeWidgetItem* m_frozenGroup = nullptr;
    QCheckBox* m_frozenCheckBox = nullptr;
    std::unique_ptr<lumi::loop::FreezeJob> m_freeze;
    std::vector<lumi::loop::ClipPlace> m_freezePlaces;  ///< what the job computes
    QTimer* m_clock = nullptr;
    bool m_isWaiting = false;
};

class ImportPackageDialog : public QDialog
{
    Q_OBJECT

public:
    /// Opens `file` and compares it with the user folder. If it cannot
    /// be read, `content().ok` is false and **Import** is off. `rate`: the output rate
    /// with which the import checks waveforms (FP3 a); 0 = store none.
    explicit ImportPackageDialog(const QString& file, QWidget* parent = nullptr, QSettings* settings = nullptr,
                               int rate = 0);

    /// The line of the message after the import about frozen clips ("Frozen clips: 2 of 3
    /// ready to play — 1 will be computed here"); empty = the loop has none.
    [[nodiscard]] static QString frozenMessage(const lumi::package::PackageResult& result);

    [[nodiscard]] const lumi::package::PackageContent& content() const { return m_content; }
    [[nodiscard]] QTreeWidget* contentList() const { return m_contentList; }
    [[nodiscard]] QTreeWidget* sameNames() const { return m_sameNames; }
    /// The lines under Notes, as text.
    [[nodiscard]] QStringList hints() const;

    /// The choice of a row under Same names (`filePath` as in `PackageFile`).
    void setChoice(const QString& filePath, lumi::core::databackup::Choice choice);
    [[nodiscard]] lumi::core::databackup::Choice choice(const QString& filePath) const;
    /// The **All:** menu.
    void setAll(lumi::core::databackup::Choice choice);
    /// The line under Same names ("Keep both renames 2 files; …").
    [[nodiscard]] QString sum() const;

    void setTarget(const QString& filePath);
    [[nodiscard]] QString target() const;
    void setOpenAfterImport(bool on);
    [[nodiscard]] bool openAfterImport() const;

    /// Import, without a message. The **Import** button calls this, reports and
    /// then emits `openRequested` if the checkbox is checked.
    lumi::package::PackageResult execute();

signals:
    /// ▶ in Same names: audition the file — the user's own or a copy of the
    /// one from the package in a throwaway folder. `art` is `package::Art`.
    void auditionRequested(int kind, const QString& file);
    /// After the import, if **Open … after import** is checked: open the main item.
    void openRequested(int kind, const QString& file);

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
    std::map<QString, QComboBox*> m_selection;  ///< per path in the package
    QComboBox* m_all = nullptr;
    QLabel* m_sum = nullptr;
    QStringList m_hints;
    QLineEdit* m_target = nullptr;
    QCheckBox* m_openAfterImport = nullptr;
    QPushButton* m_import = nullptr;
    std::unique_ptr<QTemporaryDir> m_preview;  ///< copies from the package for auditioning
};

/// The **Publish...** buttons: show the dialog for `file` (after an
/// error a message). `tone`: for the waveforms of frozen clips (stage 30i).
void showPublish(QWidget* parent, const QString& file, const FreezeAudio& tone = {});
/// File → **Publish a file...**: ask for a file of the loop family, then `showPublish`.
void showPublishFile(QWidget* parent, const FreezeAudio& tone = {});
/// **Publish...** in a window (Publish_Konzept.md §5e, set by Claude):
/// without an own file (bundled, new) a message; with unsaved
/// changes the question whether the saved version should go — if there is
/// `save`, it offers saving. Then `showPublish`.
void publishFromWindow(QWidget* parent, lumi::package::Kind kind, const QString& file, bool unsaved,
                               const std::function<QString()>& save = {}, const FreezeAudio& tone = {});
/// Import a `.lvdata`: a package in the Import package dialog, a
/// data backup in the Import data dialog (P2 a, P8 a). `file` empty = ask first.
/// With `bus`, ▶ and opening after the import play via the Loop panel
/// (`PreviewSoundFileEvent`, `LoadLoopEvent`). `rate` as for `ImportPackageDialog`.
void showImportPackage(QWidget* parent, const QString& file = {}, IEventBus* bus = nullptr, int rate = 0);

}  // namespace lumi::ui
