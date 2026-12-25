/**
 * @file StringImage.hpp
 * @brief Loop: the string image of the String group in the Instrument Creator
 *        (docs/audio/Saiten_Konzept.md §4, stage 23e; sketch approved,
 *        Patrik S132: S-U1 a, addendum S-U3 a)
 *
 * Nut on the left, bridge on the right, the string in between — to scale: the width
 * is the scale length. On it a marker **pluck** (the pluck position) and, with
 * Waveguide, one marker per pickup, **neck** and **bridge** (a humbucker
 * as two lines, `kHumbuckerDistanceMm` apart; a piezo is fixed
 * at the bridge and cannot be dragged). The markers can be dragged with the mouse
 * and set the same values as their controls.
 *
 * Not a model: the image shows what it is told and reports where
 * something is dragged to.
 */
#pragma once

#include "loop/Instrument.hpp"

#include <QWidget>

#include <array>

namespace lumi::loop
{

class StringImage : public QWidget
{
    Q_OBJECT

public:
    explicit StringImage(QWidget* parent = nullptr);

    /// What the image shows. `pluckPosition`: fraction of the string from the bridge;
    /// `scaleLengthMm`: the length from nut to bridge; `pickup`: Neck and
    /// Bridge (a kind of *None* has no marker); `withPickups`: false = no
    /// pickup markers (Extended KS).
    void set(double pluckPosition, double scaleLengthMm, const std::array<Pickup, 2>& pickup, bool withPickups);

    /// The markers that can be grabbed.
    enum Handle : int
    {
        NoHandle = -1,
        HandleStroke = 0,
        HandleNeck = 1,
        HandleBridge = 2,
    };
    /// The marker under a point; `NoHandle` = none within reach.
    [[nodiscard]] Handle gripAt(QPoint place) const;
    /// Where a marker is (for tests); one that does not exist: (-1, -1).
    [[nodiscard]] QPoint placeOf(Handle handle) const;
    /// The mouse still grabs a marker this far beside it.
    static constexpr int kHandleReach = 8;

    /// x of a fraction of the string from the bridge, and the reverse.
    [[nodiscard]] int xOf(double shareFromBridge) const;
    [[nodiscard]] double shareAt(int x) const;

    [[nodiscard]] QSize sizeHint() const override { return {260, 92}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {160, 92}; }

Q_SIGNALS:
    /// The pluck marker is being dragged: the new fraction from the bridge (within the limits of the layer).
    void strokeDragged(double shareFromBridge);
    /// A pickup marker is being dragged: `slot` 0 = Neck, 1 = Bridge; the position in mm from the bridge.
    void pickupDragged(int slot, double mmFromBridge);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    /// The string from left (nut) to right (bridge), in points.
    [[nodiscard]] int left() const;
    [[nodiscard]] int right() const;
    [[nodiscard]] int stringY() const;
    [[nodiscard]] bool draggable(int slot) const;
    void showCursor(Handle handle);

    double m_stroke = 0.13;
    double m_scaleLength = 648.0;
    std::array<Pickup, 2> m_pickups{};
    bool m_withPickups = false;
    Handle m_dragged = NoHandle;
};

}  // namespace lumi::loop
