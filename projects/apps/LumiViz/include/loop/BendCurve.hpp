/**
 * @file BendCurve.hpp
 * @brief Loop: the curve of a bend for editing — in the dialog *Edit bend...* of the
 *        instrument editor (docs/audio/Saiten_Konzept.md S-L3 a G; stage 26d, S137)
 *
 * Horizontally the time over the length of the note (0 … 1), vertically the bend in
 * quarter tones from 0 to `kBendSemitonesMax` (labeled in whole tones as in tabs:
 * ½, full, 1½, 2). Drag points; a double-click on a free position sets one, on a
 * point it removes it. A point stays between its neighbors.
 */
#pragma once

#include "loop/Articulation.hpp"

#include <QWidget>

#include <vector>

namespace lumi::loop
{

class BendCurve : public QWidget
{
    Q_OBJECT

public:
    explicit BendCurve(QWidget* parent = nullptr);

    void setPoints(const std::vector<BendPoint>& points);
    [[nodiscard]] const std::vector<BendPoint>& points() const { return m_points; }

    // --- Geometry (also for tests) --------------------------------------------
    /// Where a point lies in the widget.
    [[nodiscard]] QPointF placeOf(const BendPoint& point) const;
    /// The point for a position in the widget: time 0 … 1, bend on the grid.
    [[nodiscard]] BendPoint pointAt(QPointF place) const;
    /// The point of the curve under the position (up to 7 pixels away); -1 = none.
    [[nodiscard]] int pointNear(QPointF place) const;
    static constexpr int kBorder = 28;  ///< left for the labels, otherwise all around

    [[nodiscard]] QSize sizeHint() const override { return {420, 220}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {240, 140}; }

Q_SIGNALS:
    void changed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] QRectF field() const;
    std::vector<BendPoint> m_points;
    int m_dragged = -1;  ///< the point currently being dragged
};

}  // namespace lumi::loop
