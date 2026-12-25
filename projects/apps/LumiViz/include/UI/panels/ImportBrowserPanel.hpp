/**
 ****************************************************************************************
 * @file   ImportBrowserPanel.hpp
 * @brief  Directory browser for AVS/MilkDrop/LumiViz presets ("Effect Browser")
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * ## ImportBrowserPanel — title "Effect Browser" (since S82)
 *
 * Since S82 the visible name of the panel is "Effect Browser": besides .avs and
 * .milk it also loads our own .lvfx (loaded .avs/.milk are saved as .lvfx). The class
 * and the panel id `import_browser` stay — the dock layout and the
 * saved folder depend on the id.
 *
 * A file-browser panel (styled like the Playlist) for quickly checking imports:
 * - Shows the contents of a folder, filtered to `*.avs` / `*.milk` / `*.lvfx` / all.
 * - Double-click a folder to descend, ".." or the Up button to ascend.
 * - Double-click a preset to import it into the Multi Effect host.
 * - Drag a preset into the Effect Chain (S84): it travels as a file URL
 *   (`UI/widgets/FileList.hpp`) and becomes a preset reference there. Copy
 *   only — dragging into Explorer never moves the file; folders don't drag.
 *
 * ## Integration
 *
 * The panel does not import itself — it publishes an ImportAvsPresetEvent (or
 * ImportMilkPresetEvent) carrying the file path. MainWindow owns the import
 * orchestration (host auto-activation, render mutex, report dialog) and answers
 * with an AvsImportResultEvent, which the panel shows as a non-modal status.
 *
 * ```
 * ┌────────────────────┐  ImportAvsPresetEvent{path}  ┌────────────┐
 * │ ImportBrowserPanel │ ────────────────────────────►│ MainWindow │
 * │                    │◄──── AvsImportResultEvent ────│            │
 * └────────────────────┘                              └────────────┘
 * ```
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include <QDir>
#include <QString>

#include <string>

class QListWidget;
class QListWidgetItem;
class QPushButton;
class QLineEdit;
class QComboBox;
class QLabel;

/**
 * @class ImportBrowserPanel
 * @brief Folder browser that imports AVS/MilkDrop presets on double-click
 */
class ImportBrowserPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit ImportBrowserPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~ImportBrowserPanel() override = default;

    [[nodiscard]] int preferredArea() const override;

    /// The running preset as reported by the main window (empty = none).
    [[nodiscard]] const QString& activePreset() const { return m_lastPreset; }
    /// Folder the browser is currently showing.
    [[nodiscard]] QString folder() const { return m_dir.absolutePath(); }
    /// Change to the folder of the running preset and mark it (S93,
    /// button ◎). Leaves the view "★ Favorites", a type filter or a
    /// search text for that if they hide it. false = nothing is running / file missing.
    bool jumpToActivePreset();

    /// Per-item role Qt::UserRole+1 — what a double-click should do. Public,
    /// because it is the input contract of nextPresetRow().
    enum EntryType
    {
        Type_Up = 0,
        Type_Dir = 1,
        Type_Avs = 2,
        Type_Milk = 3,
        Type_Lvfx = 4,
        /// S89: karaoke preset (.lvkar) — loads into the karaoke layer, not into
        /// the chain. Not a "preset" in the sense of nextPresetRow()/most recently loaded
        /// and not draggable into the chain.
        Type_Karaoke = 5,
        /// Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S100): a
        /// composition (.lvcomp) — a double-click opens it in the Composer.
        /// Not a preset: not in the browsing, not among the favorites, not
        /// draggable into the chain.
        Type_Composition = 6
    };

    /**
     * @brief Neighboring row that holds a preset — the core of the
     *        hotkey navigation (docs/ui/Hotkey_Konzept.md, stage 1).
     *
     * @param types  EntryType per row in display order
     * @param from   current row, or -1 for "no selection"
     * @param delta  the sign decides the direction
     * @return row index, or -1 if there is no other preset
     *
     * Folders and ".." are skipped (no recursion, §9.2). At the end
     * of the directory it wraps around — after the last preset comes the
     * first, before the first the last (decision Patrik S60, §9.3; built
     * S129). If the current one is the only preset, -1 is returned instead of the same one.
     * Free of Qt widgets so that the rule is checkable.
     */
    [[nodiscard]] static int nextPresetRow(const QList<int>& types, int from,
                                          int delta);

    /**
     * @brief S91 (decision F1 a): set or unset a favorite without loading
     *        the preset — the right-click in the list calls this.
     *
     * The same lists as the star of the preset row (`PresetLists`): chain
     * presets and karaoke presets (.lvkar) separately. Reports the change as
     * PresetListsChangedEvent. Folders and ".." do nothing (false).
     */
    bool toggleFavorite(int series);

    /// Switch the view "★ Favorites" on or off (off = filter "All").
    void setFavoritesView(bool on);
    [[nodiscard]] bool favoritesView() const { return m_filter == Filter::Favorites; }

protected:
    void onActivate() override;
    void onDeactivate() override;
    void saveState() override;
    void restoreState() override;

private Q_SLOTS:
    void onItemDoubleClicked(QListWidgetItem* item);
    void onUpClicked();
    void onBrowseClicked();
    void onPathEntered();
    void onFilterChanged(int index);
    void onSearchChanged(const QString& text);

private:
    /// Which preset kinds to list (folders are always shown for navigation).
    enum class Filter
    {
        Avs = 0,
        Milk = 1,
        Lvfx = 2,   ///< native LumiViz effect chains
        All = 3,
        /// S91: no folder view — all favorites (chain and karaoke) from
        /// all folders as one list; path line, Up and Browse are inactive.
        Favorites = 4
    };
    void refreshFavorites();  ///< build the list of the view "★ Favorites"
    void showContextMenu(const QPoint& position);

    void setupUI();
    void setupConnections();
    void subscribeToEvents();

    void navigateTo(const QString& dirPath);
    void refresh();
    [[nodiscard]] QStringList currentNameFilters() const;
    [[nodiscard]] static int entryTypeForSuffix(const QString& suffix);
    void setStatus(const QString& text);
    void onImportResult(const std::string& path, bool ok, int noteCount);
    void onPresetStep(int delta);
    /// Forget the persisted start folder and return to the application
    /// directory, where the bundled presets/ folder lives (S73; was the home
    /// directory before). Triggered by ResetImportBrowserDirEvent from the
    /// Settings panel.
    void resetStoredDir();

    /// Adopt the running preset of the main window (S93) — remember it and,
    /// if the list shows it, mark it. Empty = nothing is running under a
    /// name. It is NOT saved, nor loaded at startup, here
    /// (UI/StartPreset.hpp); the folder of the browser stays where it is.
    void rememberRunningPreset(const QString& filePath);
    void updateJumpButton();

    /// Shared path "open entry" for double-click and
    /// browsing hotkey.
    void openEntry(int type, const QString& path);

    /// Mark the running preset in the list without loading it.
    void selectLastPresetInList();

    // UI Elements
    QLineEdit* m_pPathEdit = nullptr;
    QPushButton* m_pUpButton = nullptr;
    QPushButton* m_pJumpButton = nullptr;  ///< ◎ to the active preset (S93)
    QPushButton* m_pBrowseButton = nullptr;
    QComboBox* m_pFilterCombo = nullptr;
    QLineEdit* m_pSearchEdit = nullptr;
    QListWidget* m_pListWidget = nullptr;
    QLabel* m_pStatusLabel = nullptr;

    // State
    QDir m_dir;
    Filter m_filter = Filter::All;

    /// Most recently LOADED preset (absolute path, empty = none). Set on
    /// double-click or when browsing — i.e. exactly when a
    /// preset was really displayed, not already on a mere click.
    QString m_lastPreset;

    /// Lives for the whole panel lifetime (NOT cleared in onDeactivate) — the
    /// Settings-panel reset must reach this panel even while it is hidden.
    IEventBus::SubscriberHandle m_resetSubscription;
    /// Permanent like m_resetSubscription: the hotkey also works when this
    /// panel is not visible.
    IEventBus::SubscriberHandle m_stepSubscription;
    /// Permanent: the running preset is remembered even if this panel
    /// was never visible (S93).
    IEventBus::SubscriberHandle m_runningSubscription;
};
