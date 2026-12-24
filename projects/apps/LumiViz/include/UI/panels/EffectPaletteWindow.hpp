/**
 ****************************************************************************************
 * @file   EffectPaletteWindow.hpp
 * @brief  Non-modal window for inserting effects into the chain
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Replaces the Add combo of the effect chain (decision Patrik S79): 84 modules in
 * one flat list could neither be searched nor filtered. The window
 * stays open until it is closed, and inserts in two ways:
 *   - button "Add" / double-click / Enter: into the selected list of the chain,
 *     otherwise below the marked effect, otherwise at the end (as "+" did so far);
 *   - drag & drop: at the position in the chain tree one drags to.
 * The panel does the inserting itself — the window only reports the
 * palette index (`addRequested`, or MIME `kPaletteMime` when dragging).
 ****************************************************************************************
 */
#pragma once

#include <QStringList>
#include <QTreeWidget>
#include <QWidget>

#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;

namespace lumi::ui {

/// MIME type of a dragged palette entry; payload = index as decimal text.
inline constexpr const char* kPaletteMime = "application/x-lumiviz-palette-index";

struct EffectType;  // UI/panels/EffectPalette.hpp

/// Tree of the palette: drags entries as `kPaletteMime`.
class PaletteTree : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;

protected:
    [[nodiscard]] QStringList mimeTypes() const override;
    /// Copy only: with "Move", Qt would remove the source row after the drop.
    [[nodiscard]] Qt::DropActions supportedDropActions() const override
    {
        return Qt::CopyAction;
    }
    [[nodiscard]] QMimeData* mimeData(const QList<QTreeWidgetItem*>& items) const override;
};

class EffectPaletteWindow : public QWidget
{
    Q_OBJECT

public:
    explicit EffectPaletteWindow(QWidget* parent = nullptr);

    /// Inserting allowed? (only with an active Multi Effect visualizer)
    void setInsertEnabled(bool enabled);

    /// After a successful insertion (button OR drop): into "Recently used".
    void noteUsed(int paletteIndex);

    /// Favorites and "Recently used" as they are saved (S93) — for
    /// the context menu of the chain, which shows them without this window.
    /// Palette indices; what no longer exists in the palette is dropped.
    [[nodiscard]] static QList<int> savedFavorites();
    [[nodiscard]] static QList<int> savedRecent();
    /// `noteUsed` without a window: only update the saved list.
    static void rememberUsed(int paletteIndex);

    /// Open or bring to the front, focus in the search.
    void present();

    /// Superordinate filter (S89, KE3): only entries for which `allowed`
    /// returns true appear at all — independent of search and chips.
    /// Role chips with no allowed entry behind them disappear.
    void setParentFilter(bool (*allowed)(const EffectType&), const QString& title);

signals:
    void addRequested(int paletteIndex);

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildTree();
    void applyFilter();
    void updateDetail();
    void requestAdd();
    void toggleFavorite();
    void loadSettings();
    void saveLists() const;

    /// Palette index of the current entry, -1 for header/empty.
    [[nodiscard]] int currentIndex() const;
    [[nodiscard]] bool matches(int paletteIndex) const;
    QTreeWidgetItem* makeLeaf(QTreeWidgetItem* parent, int paletteIndex);

    QLineEdit* m_search = nullptr;
    std::vector<QToolButton*> m_originChips;  ///< je lumi::ui::Origin
    std::vector<QToolButton*> m_roleChips;    ///< je lumi::ui::Role
    PaletteTree* m_tree = nullptr;
    QTreeWidgetItem* m_favSection = nullptr;
    QTreeWidgetItem* m_recentSection = nullptr;
    QLabel* m_detail = nullptr;
    QToolButton* m_favButton = nullptr;
    QPushButton* m_addButton = nullptr;
    bool m_insertEnabled = false;
    bool (*m_allowed)(const EffectType&) = nullptr;  ///< nullptr = everything

    QList<int> m_favorites;  ///< palette indices
    QList<int> m_recent;     ///< latest first
};

}  // namespace lumi::ui
