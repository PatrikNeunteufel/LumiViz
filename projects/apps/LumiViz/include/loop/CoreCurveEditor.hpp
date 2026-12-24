/**
 * @file KernKurvenEditor.hpp
 * @brief Loop: eine Kurve ueber die Tastatur bearbeiten — Stuetzpunkte und eigene Werte einzelner Tasten
 *        (Instrumente_IC_Konzept.md §6a Punkt 5, CK2 a; Spielweisen_Konzept.md UF12 a, HA1 a; Stufe 31g)
 *
 * Das Feld zeigt die Kurve ueber den Tastenumfang des Instruments, auf der Skala der Tafel (linear oder logarithmisch).
 * - **Ziehen** an einem Stuetzpunkt (rund) bewegt ihn: waagrecht bis neben seinen Nachbarn, senkrecht in den Grenzen der
 *   Tafel; mit Shift nur den Wert. Ziehen am eigenen Wert einer Taste (Raute) bewegt nur ihren Wert.
 * - **Doppelklick** neben einem Punkt legt dort einen Stuetzpunkt an.
 * - **Rechtsklick** auf eine Taste: ihr einen eigenen Wert geben oder nehmen; auf einem Stuetzpunkt: ihn entfernen.
 *
 * Gemeldet wird erst beim Loslassen: jede Aenderung rechnet im Creator Bilder und Pegel neu.
 * Stuetzpunkte ausserhalb des Umfangs bleiben, wie sie sind (KL4-1 a). Kein Ton, keine Audio-Engine.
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
    /// So nah (in Pixeln) greift der Zeiger einen Punkt.
    static constexpr double kHandleReach = 10.0;

    /// Was das Feld zeigt.
    struct Spec
    {
        QString unit;
        double from = 0.0;  ///< Grenzen eines Punkts nach der Tafel
        double to = 1.0;
        core_models::Scale scale = core_models::Scale::Linear;
        int noteMin = 21;  ///< der Tastenumfang des Instruments
        int noteMax = 108;
        bool editable = true;  ///< false: gestimmte Werte, nur zum Ansehen

        [[nodiscard]] bool operator==(const Spec&) const = default;
    };

    explicit CoreCurveEditor(QWidget* parent = nullptr);

    void set(const core_models::Curve& curve, const Spec& spec);
    /// Die Kurve, wie sie gezeichnet ist (waehrend eines Zugs die gezogene).
    [[nodiscard]] const core_models::Curve& curve() const { return m_curve; }

    /// CK2 a: eine zweite Kurve blass dahinter, zum Vergleich der Form — auf ihrer eigenen Skala ueber die Hoehe des Felds;
    /// ohne Punkte keine.
    void setComparison(const core_models::Curve& curve, core_models::Scale scale, const QString& title);
    [[nodiscard]] const core_models::Curve& comparison() const { return m_comparison; }

    /// Wo eine Taste und ein Wert im Feld liegen, und zurueck (auch fuer Tests).
    [[nodiscard]] QPointF placeOf(int note, double value) const;
    [[nodiscard]] int noteAn(double x) const;
    [[nodiscard]] double valueAtPlace(double y) const;

    /// Ein Stuetzpunkt an dieser Taste (traegt sie schon einen, bekommt er den Wert). false = nicht bearbeitbar.
    bool insertPoint(int note, double value);
    /// Den Stuetzpunkt entfernen; der letzte bleibt (false).
    bool removePoint(int note);
    /// Der Taste einen eigenen Wert geben oder nehmen.
    bool setOwn(int note, double value);
    bool removeOwn(int note);

    [[nodiscard]] QSize sizeHint() const override { return {420, 190}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {260, 150}; }

Q_SIGNALS:
    /// Die Kurve ist geaendert (nach dem Loslassen).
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
        int note = -1;  ///< −1 = nichts
    };
    [[nodiscard]] Handle handleAt(QPointF wo) const;
    [[nodiscard]] QRectF field() const;
    /// Der gezeigte Bereich der Werte: um die Kurve, mit Luft zum Ziehen, in den Grenzen der Tafel.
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
    int m_cursor = -1;  ///< die Taste unter dem Zeiger, −1 = keine
};

}  // namespace lumi::loop
