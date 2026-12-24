/**
 * @file KitWindow.hpp
 * @brief Loop: the **Kits** window — view, copy, edit kits
 *        (docs/audio/Loop_Konzept.md §4l, decisions K7 a, K8 a, Patrik S123;
 *        stage 21c)
 *
 * Opened with **Edit kits...** in the menu of the Kit button in the drum editor.
 * - **Header:** "Kits", on the right **Undo** and **Redo** (Ctrl+Z, Ctrl+Y) — they
 *   apply to the changes to the open kit until it is saved or another one
 *   is selected.
 * - **On the left the list:** *Built-in kits* (with a lock) and *My kits*; below it
 *   **Duplicate** (an own copy, written at once), **Rename** and
 *   **Delete** (own ones only, written at once). Rename changes the title, the
 *   file keeps its name — loops that name the kit still find it.
 * - **On the right the selected kit:** title; for a bundled one the sentence
 *   "Built-in, read-only — Duplicate makes your own copy". The table: per
 *   role **Role**, **Sound** (the selection from `SoundSelection`), **Volume**,
 *   **Pan**, ▶. Below it **Add role ▾**, **Remove role**, on the right **Play all**.
 * - **Footer:** "Used by: …" (the bundled loops, the recently opened ones
 *   and the open one), **Close**, **Save**.
 *
 * The window does not play by itself: it asks with `auditionRequested`, and whoever
 * plays the loop makes the beats audible.
 */
#pragma once

#include "loop/DrumKit.hpp"
#include "loop/Loop.hpp"

#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <vector>

class QLabel;
class QMenu;
class QPushButton;
class QSlider;
class QTableWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace lumi::loop
{

class InstrumentPalette;
class SoundSelection;

class KitWindow : public QWidget
{
    Q_OBJECT

public:
    explicit KitWindow(QWidget* parent = nullptr);

    /// Read the list again (own kits may have changed) and
    /// open this kit; if it does not exist, the first of the list.
    void openFile(const QString& soundRef);
    /// Only read the list again (after an import, S125); the open kit and
    /// its unsaved changes stay.
    void reloadList();
    /// The sounds of the kit for the Sound selection (`kit:<Name>`).
    void setKitSounds(const QStringList& sounds);
    /// The loop that is open right now — it counts in "Used by".
    void setOpenLoop(const Loop& loop);

    // --- the list ------------------------------------------------------------
    /// Open another kit; unsaved changes are dropped (the question
    /// about them is asked by the list). false = it does not exist.
    bool select(const QString& soundRef);
    /// The list from top to bottom: `[Built-in kits]`, `[My kits]`, per kit
    /// its reference, the open one with `*` before it.
    [[nodiscard]] QStringList listRows() const;
    /// **Duplicate:** write the open kit as it is, as an own kit "<Titel>
    /// copy", and open it. Empty = not written; otherwise the reference.
    QString duplicate();
    /// **Rename:** change the title of an own kit and write it at once.
    /// false = no own one open, or the title is empty.
    bool renameTo(const QString& title);
    /// **Delete:** delete the open own kit and open the first of the
    /// list. false = no own one open.
    bool deleteKit();

    // --- the open kit -------------------------------------------------------
    [[nodiscard]] const DrumKit& kit() const { return m_kit; }
    [[nodiscard]] const QString& soundRef() const { return m_kit.name; }
    /// Bundled: nothing can be changed (Duplicate makes an own copy).
    [[nodiscard]] bool isWriteProtected() const;
    /// Does it differ from what was opened or last saved?
    [[nodiscard]] bool changed() const { return !(m_kit == m_template); }
    /// The row of the table that is selected; -1 = none.
    [[nodiscard]] int row() const;
    void selectRow(int row);

    // --- what the controls trigger (also for tests) -------------------
    // Every change is a step for Undo; on a bundled kit nothing happens.
    /// The role in this row plays this sound (like `DrumEditor::setSound`).
    bool setSound(int row, const QString& sound);
    /// The role plays this instrument; Note according to its kind, Length 250 ms
    /// if it did not play one before.
    bool setInstrument(int row, const QString& soundRef);
    bool setLoudness(int row, double loudness);
    bool setPan(int row, double pan);
    /// What **Add role ▾** offers: per kind the number after the highest one
    /// taken (K5 a) — "kick" if there is none, otherwise "kick 2".
    [[nodiscard]] QStringList freeRoles() const;
    /// Add a role without a sound, at its place in the order of the
    /// roles; it is selected afterwards. -1 = already there, unknown or read-only.
    int addRole(const QString& role);
    /// **Remove role.** false = no such row, or read-only.
    bool removeRole(int row);
    bool undo();
    bool redo();
    [[nodiscard]] bool canUndo() const { return !m_undoStack.empty(); }
    [[nodiscard]] bool canRedo() const { return !m_before.empty(); }
    /// **Save:** write the own kit. Empty = read-only or cannot be
    /// written; otherwise the reference that is also sent out as `saved`.
    QString save();

    /// ▶ of a row: audition its role once. false = it plays nothing.
    bool playRole(int row);
    /// **Play all:** the roles one after another, one per beat. false = none plays anything.
    bool playAll();

    /// The Sound selection of a row, like `SoundSelection::rows`.
    [[nodiscard]] QStringList soundLines(int row) const;
    /// The selection itself (for tests); nullptr = no such row.
    [[nodiscard]] SoundSelection* soundSelection(int row) const;
    /// The line on the left in the footer: "Used by: …".
    [[nodiscard]] QString userLine() const { return m_userText; }
    /// The line below the title: empty for an own kit.
    [[nodiscard]] QString hintLine() const;
    [[nodiscard]] QTreeWidget* list() const { return m_list; }
    [[nodiscard]] QTableWidget* table() const { return m_table; }
    /// The Instruments window that Instrument... opens; nullptr = never yet.
    [[nodiscard]] InstrumentPalette* instrumentWindow() const { return m_palette; }
    /// **Instrument...** in the selection of a row: open the Instruments window
    /// for this role. `showWindow` false only fills it (for tests).
    bool openPalette(int row, bool showWindow = true);
    /// **Sample file...** without a dialog: copied (`user:<name>`) or in place.
    bool takeSampleFile(int row, const QString& filePath, bool copy);

Q_SIGNALS:
    /// Audition these beats: one per track, one beat after another.
    void auditionRequested(const std::vector<lumi::loop::Track>& lanes);
    /// A tone of an instrument (from the Instruments window).
    void instrumentToneRequested(const QString& soundRef, int height);
    /// An own kit has been written (Save, Rename) — whoever names it shows it anew.
    void saved(const QString& soundRef);
    /// Own kits have been added or dropped (Duplicate, Delete).
    void kitsChanged();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    /// A row of the table.
    struct Row
    {
        QLabel* role = nullptr;
        SoundSelection* sound = nullptr;
        QSlider* loudness = nullptr;
        QSlider* pan = nullptr;
        QToolButton* play = nullptr;
    };
    void setupUI();
    void buildList();
    /// Title, hint, table, buttons from `m_kit`.
    void showAll();
    void showTable();
    void showButtons();
    /// A change to the open kit: remember for Undo, execute, show.
    bool change(const std::function<void(DrumKit&)>& action);
    bool changeRow(int row, const std::function<void(KitSound&)>& action);
    void soundSelected(int row, const QString& choice);
    void askForSampleFile(int row);
    void computeUsers();
    /// Before the change: save unsaved changes, discard them or stay? false = stay.
    bool mayLeave();
    void askAndRename();
    void askAndDelete();
    /// The menu of Add role: filled when it opens, with the roles from `freeRoles`.
    void fillRoleMenu(QMenu* menu);
    /// A role as a beat of a track.
    [[nodiscard]] static Track asTrack(const KitSound& sound);

    DrumKit m_kit;
    DrumKit m_template;  ///< as opened or last saved
    std::vector<DrumKit> m_undoStack;
    std::vector<DrumKit> m_before;
    QStringList m_kitSounds;
    Loop m_open;
    bool m_hasOpen = false;
    QString m_userText;
    std::vector<Row> m_rows;
    QPointer<InstrumentPalette> m_palette;
    int m_paletteRow = -1;

    QToolButton* m_undo = nullptr;
    QToolButton* m_redo = nullptr;
    QTreeWidget* m_list = nullptr;
    QPushButton* m_duplicate = nullptr;
    QPushButton* m_rename = nullptr;
    QPushButton* m_delete = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_hint = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_newRole = nullptr;
    QPushButton* m_removeRole = nullptr;
    QPushButton* m_all = nullptr;
    QLabel* m_users = nullptr;
    QPushButton* m_close = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_publish = nullptr;
};

}  // namespace lumi::loop
