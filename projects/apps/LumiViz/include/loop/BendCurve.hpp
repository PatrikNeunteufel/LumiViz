/**
 * @file BendKurve.hpp
 * @brief Loop: die Kurve eines Bends zum Bearbeiten — im Dialog *Edit bend...* des
 *        Instrument-Editors (docs/audio/Saiten_Konzept.md S-L3 a G; Stufe 26d, S137)
 *
 * Waagrecht die Zeit ueber die Laenge der Note (0 … 1), senkrecht die Biegung in
 * Vierteltoenen von 0 bis `kBendHalbtoeneMax` (beschriftet in Ganztoenen wie in Tabs:
 * ½, full, 1½, 2). Punkte ziehen; ein Doppelklick auf eine freie Stelle setzt einen, auf
 * einen Punkt nimmt ihn weg. Ein Punkt bleibt zwischen seinen Nachbarn.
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

    // --- Geometrie (auch fuer Tests) ------------------------------------------
    /// Wo ein Punkt im Widget liegt.
    [[nodiscard]] QPointF placeOf(const BendPoint& point) const;
    /// Der Punkt zu einer Stelle im Widget: Zeit 0 … 1, Biegung im Raster.
    [[nodiscard]] BendPoint pointAt(QPointF place) const;
    /// Der Punkt der Kurve unter der Stelle (bis 7 Pixel daneben); -1 = keiner.
    [[nodiscard]] int pointNear(QPointF place) const;
    static constexpr int kBorder = 28;  ///< links fuer die Beschriftung, sonst rundum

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
    int m_dragged = -1;  ///< der Punkt, der gerade gezogen wird
};

}  // namespace lumi::loop
