/**
 * @file SignalPath.hpp
 * @brief Loop: the "Signal path" row — the path of the tone as a series of
 *        boxes (docs/audio/Loop_Konzept.md §4j, stage 16c; sketch approved,
 *        Patrik S118, decision S1 a)
 *
 * From left to right boxes connected by arrows: one fixed box each at the front and
 * back (in the Creator Source and Level), the effect blocks in between, and before the
 * last one the button **+ Add**. Every box carries a name and a line with a
 * short value. A click selects a box, dragging reorders the effect blocks.
 * If the series does not fit the width, it wraps into another row.
 *
 * The widget knows neither layer nor clip: whoever uses it gives it the
 * boxes and listens to its signals — the Creator for the layer, the
 * Clip effects window for the clip (stage 16d).
 */
#pragma once

#include <QColor>
#include <QFont>
#include <QPalette>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QWidget>

#include <vector>

namespace lumi::loop
{

/// A box of the row.
struct PathBox
{
    QString title;             ///< „Filter"
    QString value;              ///< the line below: "High-pass ×2.3"
    bool dashed = false;  ///< dashed border: it exists exactly once (Envelope)
    bool dimmed = false;         ///< gray text: it is not doing anything right now (switched off, skipped)
    QString help;             ///< Tooltip; empty = the general one
    /// The box stands for several that are not the same in everything (Clip
    /// effects with several clips; finding Patrik S119, decisions X5 a and
    /// X5b a): its area is tinted amber
    /// (`SignalPath::deviationArea`), its short value is in
    /// `deviationText`; the border stays free for the selection. The sign in the
    /// short value is set by whoever provides it.
    bool deviates = false;

    [[nodiscard]] bool operator==(const PathBox&) const = default;
};

class SignalPath : public QWidget
{
    Q_OBJECT

public:
    explicit SignalPath(QWidget* parent = nullptr);

    /// Set the boxes: the first and the last are fixed (gray background,
    /// not draggable), those in between are the effect blocks. `selected`
    /// is the slot of the selected box (-1 = none). `addText` is on
    /// the button before the last box; `addPossible` = false shows it grayed out.
    void setBoxes(std::vector<PathBox> boxes, int selected, bool addPossible, const QString& addText);
    [[nodiscard]] const std::vector<PathBox>& boxes() const { return m_boxes; }
    /// Set only the short value of a box anew — for a value that changes continuously
    /// (the peak in the Out box), without touching selection and drag.
    void setBoxValue(int slot, const QString& value);
    [[nodiscard]] int selected() const { return m_selected; }
    [[nodiscard]] bool addPossible() const { return m_addPossible; }
    [[nodiscard]] const QString& addText() const { return m_addText; }

    /// Where a box is, and where the Add button is.
    [[nodiscard]] QRect boxRect(int slot) const;
    [[nodiscard]] QRect addRect() const;
    /// The box under a point; -1 = none.
    [[nodiscard]] int boxAt(QPoint place) const;
    /// Can this box be dragged? The first and the last cannot.
    [[nodiscard]] bool draggable(int slot) const;
    /// The number of rows the series needs at the current width.
    [[nodiscard]] int rows() const { return m_rows; }

    /// The tone for "deviates": amber, lighter in the dark theme.
    [[nodiscard]] static QColor deviationColor(const QPalette& colors);
    /// The area of a box that deviates: its background, tinted in this tone.
    [[nodiscard]] static QColor deviationArea(const QPalette& colors);
    /// The text color of its short value — easy to read on the tinted area.
    [[nodiscard]] static QColor deviationText(const QPalette& colors);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    /// A box was clicked.
    void selectedChanged(int slot);
    /// An effect block was dragged: it is to move from `from` to the slot `to`
    /// (both are slots among the boxes, counting the fixed ones).
    void shifted(int from, int to);
    /// The Add button was pressed; `bottom` is the position for a menu.
    void addRequested(QPoint bottom);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    bool event(QEvent* event) override;

private:
    /// Lay out boxes and button within the width; the height follows the number of rows.
    void arrangeBoxes();
    /// The slot a dragged effect block would get under this point.
    [[nodiscard]] int targetAt(QPoint place) const;
    void showCursor(QPoint place);
    [[nodiscard]] QFont titleFont() const;  ///< bold: the name of a box
    [[nodiscard]] QFont valueFont() const;   ///< slightly smaller: its short value

    std::vector<PathBox> m_boxes;
    std::vector<QRect> m_rects;  ///< per box
    QRect m_add;
    int m_selected = -1;
    bool m_addPossible = true;
    QString m_addText;
    int m_rows = 1;

    int m_pressed = -1;  ///< the box under the pressed mouse
    QPoint m_pressPlace;
    bool m_isDragging = false;
    int m_target = -1;       ///< while dragging: where it would go
};

}  // namespace lumi::loop
