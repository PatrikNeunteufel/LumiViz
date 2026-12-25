/**
 * @file CurveEditor.hpp
 * @brief Composer: the Curve Editor window — draw the shape of a fade or a
 *        segment, load it from presets, save it as a preset
 *        (docs/ui/Composer_Konzept.md §9, stage C4 part 2)
 *
 * **Shape canvas:** the shape in shares (x 0…1 across the extent, y = level).
 * Drag points, a double-click sets a new point or removes one, a right-click
 * selects the shape of the section; a Bézier section shows two handles. The
 * canvas knows no time.
 *
 * **CurveWindow:** a non-modal window of its own (decision Patrik S96, follow-up
 * question 2: a). At the top the preset row, in the middle the shape canvas, at
 * the bottom the parameters of the part on the clip — duration, or placement,
 * extent and "Flipped" — and the base level of the clip. The window changes
 * nothing itself: it reports the changed clip, the Composer panel executes it
 * through undo and then shows the window the new state.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`. Not a
 * seam — the window belongs to the Composer panel.
 */
#pragma once

#include "composer/Editing.hpp"
#include "composer/Composition.hpp"
#include "composer/LevelShape.hpp"

#include <QPoint>
#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

namespace lumi::composer
{

class ShapeCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeCanvas(QWidget* parent = nullptr);

    /// The shape that is shown; a mouse movement in progress ends.
    void setShape(const LevelShape& shape);
    [[nodiscard]] const LevelShape& shape() const { return m_shape; }
    /// The canvas shows the effect on the clip (decision Patrik S96): `backward` =
    /// as a fade-out, mirrored at the y axis; `flipped` = top and bottom swapped.
    /// The shape itself stays as it is — only the view changes.
    void setView(bool backward, bool flipped);
    [[nodiscard]] bool backward() const { return m_backward; }
    [[nodiscard]] bool flipped() const { return m_flipped; }
    /// Off: view only.
    void setEditable(bool on);
    [[nodiscard]] bool editable() const { return m_editable; }

    // --- Steps (also for tests); each one emits `changed` ------------------
    /// Set a point; it takes over the shape of the section it falls into.
    void insertPoint(double x, double y);
    /// Remove a point — not the first, not the last.
    void deletePoint(int point);
    /// The shape of the section that starts at `point`.
    void setSectionShape(int point, CurveShape shape);

    // --- Geometry (also for tests) ------------------------------------------
    /// Where the point (x, y) OF THE SHAPE lies on the canvas — in the view.
    [[nodiscard]] QPoint placeOf(double x, double y) const;
    [[nodiscard]] QPoint pointPlace(int point) const;
    /// One of the two Bézier handles (`nr` 0 or 1) of the section that starts at
    /// `point`; (-1,-1) = the section is not a Bézier curve.
    [[nodiscard]] QPoint handlePlace(int point, int nr) const;
    /// The point under `place`, -1 = none.
    [[nodiscard]] int pointAt(QPoint place) const;
    [[nodiscard]] int selectedPoint() const { return m_selected; }

Q_SIGNALS:
    /// A step is done (mouse released, point set, shape selected).
    void changed(const lumi::composer::LevelShape& shape, const QString& what);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    [[nodiscard]] QSize sizeHint() const override { return {380, 240}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {200, 140}; }

private:
    [[nodiscard]] QRect field() const;
    [[nodiscard]] double xOf(int px) const;
    [[nodiscard]] double yOf(int py) const;
    /// The section `x` falls into: the point at which it starts.
    [[nodiscard]] int sectionAt(double x) const;
    /// May the point be moved in this direction?
    [[nodiscard]] bool isFixedX(int point) const;
    [[nodiscard]] bool isFixedY(int point) const;

    LevelShape m_shape;
    bool m_editable = true;
    bool m_backward = false;
    bool m_flipped = false;
    int m_selected = -1;

    enum class Drag
    {
        None,
        Point,
        Handle,
    };
    Drag m_drag = Drag::None;
    int m_dragPoint = -1;
    int m_dragHandleIndex = 0;       ///< which handle
    bool m_moved = false;
    LevelShape m_beforeDrag;
};

class CurveWindow : public QWidget
{
    Q_OBJECT

public:
    explicit CurveWindow(QWidget* parent = nullptr);

    /// Show the part of a clip. `clip` nullptr or a part the clip does not have:
    /// the window is empty and says how to open a curve.
    void showState(const VisualClip* clip, Part part, const QString& name, bool editable);
    [[nodiscard]] Part part() const { return m_part; }
    [[nodiscard]] bool hasCurve() const { return m_hasValue; }
    [[nodiscard]] ShapeCanvas* area() const { return m_canvas; }

    // --- Presets (also for tests) --------------------------------------------
    /// Load the shape of a preset of this kind. false = does not exist.
    bool loadPreset(const QString& name);
    /// Save the shown shape as a user preset.
    bool savePreset(const QString& name);
    /// Delete the user preset. false = bundled or does not exist.
    bool deletePreset(const QString& name);

Q_SIGNALS:
    /// The clip with the change — the panel executes it.
    void clipChanged(const lumi::composer::VisualClip& clip, const QString& what);

private:
    void setupUI();
    /// Read the list of presets again and select the one that matches the shape.
    void showPresets();
    /// The fields at the bottom from `m_clip`.
    void showValues();
    [[nodiscard]] LevelShape* shape();
    [[nodiscard]] ShapeKind kind() const;
    /// A change of duration, extent or placement: first make the visible state
    /// permanent (decision Patrik S96), then `tu`, then report.
    template <typename Action>
    void changeValue(const QString& what, Action tu);

    VisualClip m_clip;
    Part m_part;
    bool m_hasValue = false;
    bool m_editable = false;

    QLabel* m_title = nullptr;
    QComboBox* m_presets = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_delete = nullptr;
    ShapeCanvas* m_canvas = nullptr;
    QLabel* m_hint = nullptr;
    QLabel* m_view = nullptr;        ///< says when the canvas shows a mirrored view
    QLabel* m_durationTitle = nullptr;
    QDoubleSpinBox* m_duration = nullptr;  ///< duration of the fade or extent of the segment
    QLabel* m_now = nullptr;          ///< "now 2.1 s" when the part is compressed
    QLabel* m_placementTitle = nullptr;
    QDoubleSpinBox* m_placement = nullptr;
    QCheckBox* m_flipped = nullptr;
    QDoubleSpinBox* m_base = nullptr;
};

}  // namespace lumi::composer
