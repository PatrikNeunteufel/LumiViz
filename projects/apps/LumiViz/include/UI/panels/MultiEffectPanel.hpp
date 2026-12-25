/**
 ****************************************************************************************
 * @file   MultiEffectPanel.hpp
 * @brief  Tree editor for the Multi Effect host's effect chain (Import Roadmap 5.7b)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 0.1.0
 *
 * @details
 * A dockable panel that edits the `MultiEffectVisualizer`'s effect chain: a tree
 * view of the nested lists/effects (add / remove / reorder / enable) plus a
 * per-node parameter editor (spinners, colors, EEL script fields). All chain
 * mutations run under the widget's renderMutex() and re-run compileChain(), the
 * editable-chain contract from decision E5.
 *
 * The panel follows the active visualizer via VisualizerChangedEvent; it is only
 * active when the "Multi Effect" host is selected (otherwise it shows a hint).
 ****************************************************************************************
 */

#pragma once

#include "UI/panels/PanelBase.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/modules/ColorGradientModule.hpp"  // gradient combo delegate backing

#include <QList>
#include <QPointer>
#include <QTreeWidget>

class QFormLayout;

#include <array>
#include <functional>
#include <vector>

class QComboBox;
class QToolButton;
class QVBoxLayout;
class QScrollArea;
class QLabel;
class QMutex;
class QNetworkAccessManager;
class QTimer;
class MultiEffectVisualizer;
namespace lumi::ui
{
enum class MilkElement;
}
namespace lumi::ui {
class PresetRow;
class EffectPaletteWindow;
}

/// Where a drop landed relative to the target item (public mirror of Qt's
/// protected QAbstractItemView::DropIndicatorPosition).
enum class ChainDrop
{
    OnItem,    ///< onto the item (into a list, else after a leaf)
    Above,     ///< as a sibling before the target
    Below,     ///< as a sibling after the target
    Viewport,  ///< onto empty space -> end of root
};

/**
 * @class ChainTreeWidget
 * @brief QTreeWidget that reports internal drops to a callback instead of
 *        moving items itself.
 *
 * The effect chain (not the view) owns node ordering, so the view must never
 * mutate on its own — that would desync the path-in-UserRole model. dropEvent
 * forwards (source, target, where) to @ref onDrop and swallows the event; the
 * panel mutates the chain and rebuilds the tree from it. No Q_OBJECT: only a
 * virtual override, no new signals -> no moc needed.
 */
class ChainTreeWidget : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;

    std::function<void(QTreeWidgetItem* src, QTreeWidgetItem* target, ChainDrop where)>
        onDrop;
    /// An entry from the palette window was dropped (S79).
    std::function<void(int paletteIndex, QTreeWidgetItem* target, ChainDrop where)>
        onPaletteDrop;
    /// Preset files were dropped (S84): from the Effect Browser or the
    /// Explorer, as file URLs (`UI/widgets/FileDrag.hpp`).
    std::function<void(const QStringList& files, QTreeWidgetItem* target, ChainDrop where)>
        onFileDrop;
    std::function<void()> onDeleteKey;  ///< Delete/Backspace pressed

    /// Minimum column widths (S78, decision 2a): no column becomes narrower than its
    /// entry; the last one fills the rest. If the sum no longer fits into the viewport,
    /// ONLY the tree scrolls, with its own bar — the panel never gets wider because of
    /// it. Call once after setting the columns.
    void setColumnMinimums(const QList<int>& minimums);

    /// Drag-and-drop settings of the chain tree in ONE place (S80): the panel
    /// calls them when it is built, and so does the UI test (`test_PaletteUi`) —
    /// otherwise the test would check a configuration that does not exist in the panel.
    void configureDragDrop();

protected:
    /// Besides the tree's own rows, also accept palette entries (`lumi::ui::kPaletteMime`)
    /// and preset files (`text/uri-list`, S84) — only then does Qt show the
    /// insertion indicator while dragging.
    [[nodiscard]] QStringList mimeTypes() const override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    /// Clamps the adjustable columns to their minimum and stretches the last one
    /// to the rest of the viewport (never below its minimum).
    void fitColumns();

    QList<int> m_columnMinimums;
    bool m_fitting = false;  ///< Recursion lock (resizeSection -> sectionResized)
};

/**
 * @class MultiEffectPanel
 * @brief Dockable tree editor for the multi-effect chain.
 */
class MultiEffectPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit MultiEffectPanel(ServiceContainer& services, QWidget* parent = nullptr);
    /// Restricted mode for the karaoke panel (KE2, decision K2 a): bound to the
    /// karaoke layer, tree and toolbar hidden, the editor is fixed on the
    /// lyrics node of the layer. Every edit is written to the store of the
    /// layer shortly afterwards.
    struct KaraokeLyrics {};
    MultiEffectPanel(ServiceContainer& services, KaraokeLyrics, QWidget* parent = nullptr);
    /// Second restricted mode (KE3): the trail list of the layer as a short
    /// chain — tree and toolbar visible, the palette only shows modules of the
    /// roles Transform and Color (decision K1 a), the Lyrics Trail is fixed at the
    /// end (not removable, not clonable, always last).
    struct KaraokeTrail {};
    MultiEffectPanel(ServiceContainer& services, KaraokeTrail, QWidget* parent = nullptr);
    /// Read tree and editor afresh from the visualizer (after a load from outside).
    void rereadTree();

    // --- Trail presets in the chain (S92, Patrik's request) — `TrailPresetStore` ---
    //
    // The same list that shapes the trail of the layer in the karaoke panel can
    // be inserted into an effect chain and extracted from one.

    /// Insert the trail preset `name` into the chain as an Effect List: `targetCombo` a
    /// list -> inside as the last element, an effect -> directly below it,
    /// empty -> at the end of the chain. The list blends additively into the image
    /// (`trailpresets::forChain`). false = does not exist / no chain tree.
    bool insertTrailPreset(const QString& name, const QList<int>& targetCombo);
    /// Save the Effect List at `path` including its children as a trail preset of the
    /// user's own — without a dialog. false = not an Effect List, or a write error.
    bool saveAsTrailPreset(const QList<int>& path, const QString& name);
    /// Context menu of the chain tree for the node at `path` (empty = free area): "Save as trail preset…"
    /// only on an Effect List, "Add trail preset" with all trail presets always. On a Milkdrop node, one of
    /// its sections or elements (S93) first "Add custom wave", "Add custom shape", "Add sprite…".
    /// Always (S93): "Add module" with the favorites and the most recently used modules of the palette,
    /// "Add preset" with the favorites and the most recently used presets of the chain.
    void fillChainMenu(class QMenu& menu, const QList<int>& path);
    /// Insert a palette entry relative to `targetCombo` (S93; the core of "+", double-click in the palette
    /// and "Add module" in the context menu): list or host group -> inside, effect -> directly below it,
    /// empty -> at the end; a Milkdrop element into the Milkdrop node at `targetCombo`. Updates
    /// "Recently used" of the palette. false = nothing inserted.
    bool insertModule(int paletteIndex, const QList<int>& targetCombo);
    /// Insert a preset file into the chain as a preset link (S93) — the same
    /// way as dragging from the Effect Browser, the place as in
    /// `insertTrailPreset`. false = no chain tree, file unreadable or
    /// depth rule (in which case the user has seen a message).
    bool insertPresetLink(const QString& file, const QList<int>& targetCombo);
    /// Put a wave, shape or sprite into the Milkdrop node at `anchor` (the
    /// node itself, a section or an element) and mark the new one.
    /// `image` (sprite only): image file, entered as Image. false =
    /// not a Milkdrop node, or upper limit reached.
    bool insertMilkElementAt(lumi::ui::MilkElement kind, const QList<int>& anchor,
                             const QString& image = {});
    /// Eye of the root of the bound tree — in trail mode "Trail on/off".
    [[nodiscard]] bool rootOn();
    void setRootOn(bool on);
    ~MultiEffectPanel() override = default;

    // --- Karaoke layer as a whole (only useful in restricted mode) ---
    /// Load a karaoke preset; false = unreadable or not a karaoke file (the
    /// layer then stays as it is).
    bool loadKaraoke(const QString& file, QStringList* report = nullptr);
    /// Write the state of the layer to `file`.
    bool saveKaraoke(const QString& file);
    /// Back to the bundled appearance.
    void karaokeDefaults();
    /// Write the layer to its store NOW (otherwise shortly after each edit).
    void saveKaraokeNow();
    [[nodiscard]] bool hasHost() const { return m_host != nullptr; }
    /// Visualizer and render mutex the panel is attached to (null without a host).
    [[nodiscard]] MultiEffectVisualizer* host() const { return m_host; }
    [[nodiscard]] QMutex* renderMutex() const { return m_mutex; }
    /// Does the running chain show lyrics itself (then the layer steps back)?
    [[nodiscard]] bool chainShowsLyrics();

    /// The panel brings its own scroll areas (outside horizontal, tree
    /// and editor vertical) — no second one from Qt-ADS around it (S78).
    [[nodiscard]] bool scrollsItself() const override { return true; }

    /// Which tree of the visualizer the panel edits (KE2, decision K2 a):
    /// the effect chain (default) or the karaoke layer (`karaokeChain()`).
    /// `KaraokeTrail`: only the trail list of the layer (its child 1) as root.
    enum class Tree { Chain, Karaoke, KaraokeTrail };
    void setTree(Tree tree);
    [[nodiscard]] Tree tree() const { return m_treeKind; }

private:
    /// Root of the bound tree — call only with m_host set.
    [[nodiscard]] lumi::multieffect::ChainNode& rootNode();
    /// Recompile the bound tree (under the render mutex).
    void recompile();
    Tree m_treeKind = Tree::Chain;
    /// Restricted mode: the node on which the editor is fixed
    /// (empty = normal operation with a tree).
    QList<int> m_fixedPath;
    /// After each rebuild of the tree: in restricted mode bring the fixed
    /// node back into the editor.
    void showFixedNode();
    QTimer* m_karaokeSaveTimer = nullptr;  ///< collects edits before writing
    /// Preset row of the chain (S89) — only in normal operation, not in the
    /// tabs of the karaoke panel (which has its own).
    lumi::ui::PresetRow* m_presetRow = nullptr;
    void setUpKaraokeSaving();
    /// Trail mode, under the render mutex after each structure change: the
    /// Lyrics Trail is again the last item at the top level.
    void arrangeKaraokeTrail();
    /// Trail mode: is `path` the fixed Lyrics Trail node? (under the mutex)
    [[nodiscard]] bool isFixedTrail(const QList<int>& path);

    void setupUI();
    void connectToActiveVisualizer();
    void setHost(MultiEffectVisualizer* host, QMutex* mutex);

    // Tree <-> chain
    /// Rebuild the tree. `keepExpansionState` (S82): collapsed
    /// containers stay closed (structure change); false = everything open
    /// (freshly loaded chain).
    void rebuildTree(bool keepExpansionState = false);
    /// Camera approval dialog (S70): asks ONCE per loaded chain if it contains
    /// a camera source and the approval of this app run is still missing — the
    /// dialog itself is the explicit user action of the camera contract
    /// (Offene_Punkte §7). Runs queued after rebuildTree.
    void checkCameraPermission();
    void addTreeItem(QTreeWidgetItem* parentItem,
                     const lumi::multieffect::ChainNode& node, QList<int> path);
    [[nodiscard]] lumi::multieffect::ChainNode* nodeAtPath(const QList<int>& path);
    /// Origin header for the shader export of this node (S72) — empty if the
    /// type carries no origin or it is not filled in. Takes the STATE AT THE TIME
    /// OF THE CALL, so that an import made in the meantime ends up in the export.
    [[nodiscard]] QString originHeaderFor(const QList<int>& path);
    /// Import hints of the most recently loaded ISF shader per node (S72).
    /// They are shown as a row IN THE PANEL, not in a dialog (Patrik's decision:
    /// "this should not show a dialog box but simply be in the panel") — one
    /// dialog per effect when loading a chain would be a click orgy. Deliberately
    /// at runtime only: the hints apply to the shader just loaded, not to the
    /// preset.
    QHash<std::uint64_t, QString> m_isfHints;
    /// Most recently loaded/saved node preset per node (S83):
    /// the preset combo shows it again after the editor is rebuilt, after the
    /// first change as "(unsaved) – Name" (Patrik's decision a).
    /// At runtime only, like m_isfHints.
    /// Key `nodeId/section/element` — section −1 = the node itself,
    /// otherwise a Milkdrop element (1 Wave, 2 Shape, 4 Sprite).
    struct PresetMarker
    {
        QString name;
        bool changed{false};
        std::uint64_t nodeId{0};
        int section{-1};
        int element{-1};
    };
    QHash<QString, PresetMarker> m_presetMarkers;
    /// Combo of the preset row in the open editor (lives with m_propPage).
    QPointer<QComboBox> m_presetCombo;
    QString m_presetComboKey;
    /// Marks the preset as changed and updates the combo.
    /// Caller: `mutate` (every parameter mutation goes through there).
    void markPresetChanged(const QString& key);
    [[nodiscard]] QList<int> currentPath() const;
    /// All selected item paths (same parent, sorted by index). Falls back to the
    /// current item when the selection is empty.
    [[nodiscard]] QList<QList<int>> selectedPaths() const;
    [[nodiscard]] QTreeWidgetItem* itemAtPath(const QList<int>& path) const;
    void selectByPath(const QList<int>& path);
    /// SSOT follow-up (S76): sets the eyes, element labels and section counters
    /// of a Milkdrop node to the current preset state — the opposite direction
    /// to the eye→check box coupling, so that the panel check box "… active" does
    /// not leave the tree behind.
    void syncMilkEyes(const QList<int>& nodePath);
    void selectPaths(const QList<QList<int>>& paths);
    /// Keep only selected items on the current item's level (same effect list).
    void enforceSameLevelSelection();

    // Mutations (all lock the render mutex + recompile)
    /// `changesPreset = false` for fields that no node preset
    /// saves (name, description) — otherwise the preset combo
    /// jumps to "(unsaved)".
    void mutate(const QList<int>& path,
                const std::function<void(lumi::multieffect::ChainNode&)>& fn,
                bool changesPreset = true);
    void mutateStructure(const std::function<void()>& fn);
    void setNodeEnabled(const QList<int>& path, bool enabled);
    /// "+": open the palette window or bring it to the front (S79).
    void openPalette();
    /// Insert a palette entry at the selection (button "Add" in the window).
    void onAddEffect(int paletteIndex);
    /// Insert a palette entry at the drop position (drag from the window).
    void onPaletteDrop(int paletteIndex, QTreeWidgetItem* target, ChainDrop where);
    /// Insert preset files at the drop position as preset links (S84,
    /// drag from the Effect Browser/Explorer) — in the order dragged.
    void onPresetFileDrop(const QStringList& files, QTreeWidgetItem* target, ChainDrop where);
    /// Insertion place of a drop (parent path + position, -1 = append) by
    /// the same rules as for moving. Under the render mutex.
    void dropPlace(const QList<int>& targetPath, ChainDrop where, QList<int>& parentPath,
                 int& pos);
    /// Shared core: insert a new node as the `pos`-th child of `parentPath`
    /// (pos < 0 = append), mark it, build the editor.
    /// `file` (S84): preset file for entries with `fromFile` — not empty
    /// = no file dialog.
    bool insertPaletteNode(int paletteIndex, const QList<int>& parentPath, int pos,
                           const QString& file = {});
    /// Milkdrop element (wave/shape/sprite) into the Milkdrop node at `anchorPath`.
    bool insertMilkElement(int paletteIndex, const QList<int>& anchorPath);
    /// "Preset as Group" (S82): preset file → content of a host group, with
    /// messages (problems, nested groups). Empty `file` = file
    /// dialog (sets `file`). false = cancelled or unreadable.
    bool loadPresetGroup(QString& file,
                           std::vector<lumi::multieffect::ChainNode>& outContent);
    /// Rename a node (S82) — under the render mutex (from mutate). Host
    /// groups keep unique names, Host Switcher lists follow.
    void renameLocked(lumi::multieffect::ChainNode& n, std::string fresh);
    void onRemove();
    void onClone();
    void onMove(int delta);
    void onDropRequested(QTreeWidgetItem* src, QTreeWidgetItem* target,
                         ChainDrop where);
    /// Move src to the drop destination while the render mutex is held (called
    /// from within mutateStructure). Returns true + the new path on success.
    bool moveNodeLocked(const QList<int>& srcPath, const QList<int>& targetPath,
                        ChainDrop where, QList<int>& finalPath);
    /// Move several same-parent nodes as a block to the drop destination.
    bool moveNodesLocked(const QList<QList<int>>& srcPaths, const QList<int>& targetPath,
                         ChainDrop where, QList<QList<int>>& finalPaths);
    void onItemChanged(QTreeWidgetItem* item, int column);
    void onSelectionChanged();

    // Property editor
    void buildPropertyEditor(const QList<int>& path);
    void clearPropertyEditor();
    /// Width contract of the editor (S78), central for EVERY node type — runs
    /// over the finished page at the end of buildPropertyEditor: fields get the
    /// minimum width, combos no longer follow their longest entry, description
    /// texts wrap and must not widen the page,
    /// code fields scroll internally. Docs: MultiEffectPanel.md §Feldbreiten.
    void limitFieldWidths(QFormLayout* form);
    /// Minimum width of the editor area = minimum width of the current page;
    /// if the dock is narrower, the outer scroll area scrolls sideways (S78).
    /// Queued after building: new children only count once they are shown.
    void updateMinimumWidth();
    /// Width between the field and the outer edge of the editor (inner margin,
    /// frame, vertical bar) — a component of both minimum widths.
    [[nodiscard]] int editorFrame() const;
    /// Row "Preset" (load/save/delete) — applies to every node type, see
    /// `NodePresetStore` and Knoten-Parameter-Konzept §3.
    /// `section`/`element` (S83): −1 = the node; otherwise a Milkdrop element
    /// (counted as in splitMilkPath). `rawPath` = tree path for the rebuild.
    void addPresetRow(QFormLayout* form, const QList<int>& path, const QList<int>& rawPath,
                      const lumi::multieffect::EffectParams& params, int section = -1,
                      int element = -1);
    /// Save dialog: name + deselectable fields. false = cancelled.
    /// Deselected fields are missing in the file and stay as they are when loading.
    /// `all` = the selectable fields (node or Milkdrop element, S83).
    bool askPresetToSave(const QStringList& all, QString& outName, QStringList& outFields);
    /// Image row of the image nodes: status + "Choose…"/"Clear" (S50 requirement).
    /// `set(node, filename, base64)` writes both fields in one go.
    void addImageRow(
        QFormLayout* form, const QList<int>& path, const std::string& filename,
        const std::string& imageData,
        std::function<void(lumi::multieffect::ChainNode&, std::string, std::string)> set);
    /// 7x7 lattice for the convolution kernel (49 values, center highlighted).
    void addKernelGrid(QFormLayout* form, const QList<int>& path,
                       const std::array<int, 49>& kernel);
    /// Node list of the color map (position 0..255 + color, +/−).
    void addGradientStops(QFormLayout* form, const QList<int>& path,
                          const std::vector<int>& stopPos,
                          const std::vector<uint32_t>& stopColor);

    MultiEffectVisualizer* m_host = nullptr;
    QMutex* m_mutex = nullptr;

    /// Shadertoy import (strand S3): GET only at the push of a button, created lazily
    QNetworkAccessManager* m_netManager = nullptr;

    ChainTreeWidget* m_tree = nullptr;
    lumi::ui::EffectPaletteWindow* m_palette = nullptr;  ///< lazy, S79
    bool m_active = false;  ///< Multi-effect visualizer attached?
    QToolButton* m_addButton = nullptr;
    QToolButton* m_removeButton = nullptr;
    QToolButton* m_cloneButton = nullptr;
    QToolButton* m_upButton = nullptr;
    QToolButton* m_downButton = nullptr;
    QScrollArea* m_propScroll = nullptr;
    QWidget* m_propContainer = nullptr;
    QVBoxLayout* m_propLayout = nullptr;
    QWidget* m_propPage = nullptr;  ///< current editor page (deleted as a whole)
    QLabel* m_hint = nullptr;

    bool m_updating = false;   ///< guards item-changed while rebuilding
    bool m_selecting = false;  ///< guards recursive selection enforcement
    /// Camera dialog already shown (per loaded chain; reset on
    /// EffectChainChangedEvent/setHost — structure edits do not ask again).
    bool m_cameraDialogShown = false;

    /// Non-null backing for the gradient combo's preview delegate (the delegate
    /// renders each preset into its own temp module; it only needs a live ptr).
    lumi::modules::ColorGradientModule m_gradientPreview;
};
