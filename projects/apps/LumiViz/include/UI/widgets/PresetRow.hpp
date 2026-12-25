/**
 * @file PresetRow.hpp
 * @brief Preset row of the "Effect Chain" and "Karaoke" panels (S89)
 *
 * Task from Patrik, S89: presets can be loaded and saved not only via the File menu and the
 * Effect Browser, but also in the panel itself — the same way in
 * both panels:
 *
 *   Preset: [ Name * ▾ ]  ★  Load…  Save  Save As…
 *
 * The dropdown shows the running preset at the top (with an asterisk as long as it
 * carries unsaved changes), below it the **favorites** and the
 * **ten most recently used** (UI/PresetLists.hpp) — not all files of a
 * folder. A selection **loads immediately** (decision 1a); the mouse wheel changes
 * nothing. ★ makes the running preset a favorite. There is no delete
 * button (decision 2a): what is missing drops out of the list when clicked.
 *
 * The row itself loads and saves nothing — it only reports; the panels
 * attach the paths to it.
 */

#pragma once

#include "UI/PresetLists.hpp"

#include <QString>
#include <QWidget>

class QComboBox;
class QHBoxLayout;
class QToolButton;

namespace lumi::ui
{

class PresetRow : public QWidget
{
    Q_OBJECT

public:
    explicit PresetRow(PresetKind kind, QWidget* parent = nullptr);

    /// The running preset (empty = none / new). Rebuilds the dropdown.
    void setRunning(const QString& filePath);
    [[nodiscard]] QString running() const { return m_running; }
    /// Unsaved changes? Shows the asterisk behind the name.
    void setChanged(bool changed);
    /// Reread the lists (after PresetListsChangedEvent).
    void refresh();
    /// Operable? (not without a multi-effect visualizer)
    void setOperable(bool on);
    /// Further buttons behind "Save As…" (e.g. "Default" in the karaoke panel).
    void appendButton(QWidget* button);

    /// Text of the first row when no preset is running.
    void setNoNameText(const QString& text);

    /// Fixed entry "start afresh" directly below the running preset (S93,
    /// Patrik's request) — always there, even if a new chain is already running.
    /// Selecting it reports `fresh()`; empty = no such entry.
    void setNewEntry(const QString& text);

signals:
    void fresh();                           ///< the entry "start afresh"
    void loadFile(const QString& filePath);  ///< Selection in the dropdown
    void loadDialog();                   ///< „Load…"
    void savePreset(bool saveAs);          ///< „Save" / „Save As…"
    void listsChanged();               ///< ★ toggled or a missing entry removed

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildList();

    PresetKind m_kind;
    QString m_running;
    QString m_noName;
    QString m_newEntry;  ///< empty = no entry "start afresh"
    bool m_changed = false;
    QComboBox* m_combo = nullptr;
    QToolButton* m_star = nullptr;
    QHBoxLayout* m_layout = nullptr;
};

}  // namespace lumi::ui
