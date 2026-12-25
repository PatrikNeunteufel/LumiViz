/**
 * @file CoreCurveEditor.hpp
 * @brief Loop: edit a curve over the keyboard — support points and own values of single keys
 *        (Instrumente_IC_Konzept.md §6a item 5, CK2 a; Spielweisen_Konzept.md UF12 a, HA1 a; stage 31g)
 *
 * The field shows the curve over the key range of the instrument, on the scale of the parameter table (linear or
 * logarithmic).
 * - **Dragging** a support point (round) moves it: horizontally up to next to its neighbours, vertically within the
 *   limits of the parameter table; with Shift only the value. Dragging the own value of a key (diamond) moves only its
 *   value.
 * - **Double click** next to a point creates a support point there.
 * - **Right click** on a key: give it an own value or take it away; on a support point: remove it.
 *
 * Reporting happens only on release: every change recomputes images and level in the creator.
 * Support points outside the key range stay as they are (KL4-1 a). No audio, no audio engine.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"

#include <QPointF>
#include <QRectF>
#include <QWidget>

namespace lumi::loop
{

class CoreCurveEditor : public QWidget
{
    Q_OBJECT

public:
    /// How close (in pixels) the cursor grabs a point.
    static constexpr double kHandleReach = 10.0;

    /// What the field shows.
    struct Spec
    {
        QString unit;
        double from = 0.0;  ///< Limits of a point according to the parameter table
        double to = 1.0;
        core_models::Scale scale = core_models::Scale::Linear;
        int noteMin = 21;  ///< the key range of the instrument
        int noteMax = 108;
        bool editable = true;  ///< false: tuned values, for viewing only

        [[nodiscard]] bool operator==(const Spec&) const = default;
    };

    explicit CoreCurveEditor(QWidget* parent = nullptr);

    void set(const core_models::Curve& curve, const Spec& spec);
    /// The curve as drawn (during a drag the dragged one).
    [[nodiscard]] const core_models::Curve& curve() const { return m_curve; }

    /// CK2 a: a second curve pale behind it, for comparing the shape — on its own scale over the height of the field;
    /// none without points.
    void setComparison(const core_models::Curve& curve, core_models::Scale scale, const QString& title);
    [[nodiscard]] const core_models::Curve& comparison() const { return m_comparison; }

    /// Where a key and a value lie in the field, and back (also for tests).
    [[nodiscard]] QPointF placeOf(int note, double value) const;
    [[nodiscard]] int noteAt(double x) const;
    [[nodiscard]] double valueAtPlace(double y) const;

    /// A support point at this key (if it already carries one, that one gets the value). false = not editable.
    bool insertPoint(int note, double value);
    /// Remove the support point; the last one stays (false).
    bool removePoint(int note);
    /// Give the key an own value or take it away.
    bool setOwn(int note, double value);
    bool removeOwn(int note);

    [[nodiscard]] QSize sizeHint() const override { return {420, 190}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {260, 150}; }

Q_SIGNALS:
    /// The curve has changed (after release).
    void curveChanged(const lumi::core_models::Curve& curve);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct Handle
    {
        bool own = false;
        int note = -1;  ///< −1 = nothing
    };
    [[nodiscard]] Handle handleAt(QPointF where) const;
    [[nodiscard]] QRectF field() const;
    /// The range of values shown: around the curve, with room for dragging, within the limits of the parameter table.
    void measureRange();
    void notify();
    void askValue(int note, bool own);

    core_models::Curve m_curve;
    Spec m_spec;
    core_models::Curve m_comparison;
    core_models::Scale m_comparisonScale = core_models::Scale::Linear;
    QString m_comparisonTitle;
    double m_bottom = 0.0;
    double m_top = 1.0;
    Handle m_drag;
    bool m_moved = false;
    int m_cursor = -1;  ///< the key under the cursor, −1 = none
};

}  // namespace lumi::loop
