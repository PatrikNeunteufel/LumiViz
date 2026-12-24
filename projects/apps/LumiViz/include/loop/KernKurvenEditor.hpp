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

class KernKurvenEditor : public QWidget
{
    Q_OBJECT

public:
    /// So nah (in Pixeln) greift der Zeiger einen Punkt.
    static constexpr double kGriff = 10.0;

    /// Was das Feld zeigt.
    struct Angabe
    {
        QString einheit;
        double von = 0.0;  ///< Grenzen eines Punkts nach der Tafel
        double bis = 1.0;
        core_models::Scale skala = core_models::Scale::Linear;
        int noteMin = 21;  ///< der Tastenumfang des Instruments
        int noteMax = 108;
        bool bearbeitbar = true;  ///< false: gestimmte Werte, nur zum Ansehen

        [[nodiscard]] bool operator==(const Angabe&) const = default;
    };

    explicit KernKurvenEditor(QWidget* parent = nullptr);

    void setze(const core_models::Curve& kurve, const Angabe& angabe);
    /// Die Kurve, wie sie gezeichnet ist (waehrend eines Zugs die gezogene).
    [[nodiscard]] const core_models::Curve& kurve() const { return m_kurve; }

    /// CK2 a: eine zweite Kurve blass dahinter, zum Vergleich der Form — auf ihrer eigenen Skala ueber die Hoehe des Felds;
    /// ohne Punkte keine.
    void setzeVergleich(const core_models::Curve& kurve, core_models::Scale skala, const QString& titel);
    [[nodiscard]] const core_models::Curve& vergleich() const { return m_vergleich; }

    /// Wo eine Taste und ein Wert im Feld liegen, und zurueck (auch fuer Tests).
    [[nodiscard]] QPointF ortVon(int note, double wert) const;
    [[nodiscard]] int noteAn(double x) const;
    [[nodiscard]] double wertAnOrt(double y) const;

    /// Ein Stuetzpunkt an dieser Taste (traegt sie schon einen, bekommt er den Wert). false = nicht bearbeitbar.
    bool fuegePunktEin(int note, double wert);
    /// Den Stuetzpunkt entfernen; der letzte bleibt (false).
    bool entfernePunkt(int note);
    /// Der Taste einen eigenen Wert geben oder nehmen.
    bool setzeEigenen(int note, double wert);
    bool entferneEigenen(int note);

    [[nodiscard]] QSize sizeHint() const override { return {420, 190}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {260, 150}; }

Q_SIGNALS:
    /// Die Kurve ist geaendert (nach dem Loslassen).
    void kurveGeaendert(const lumi::core_models::Curve& kurve);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct Griff
    {
        bool eigener = false;
        int note = -1;  ///< −1 = nichts
    };
    [[nodiscard]] Griff griffAn(QPointF wo) const;
    [[nodiscard]] QRectF feld() const;
    /// Der gezeigte Bereich der Werte: um die Kurve, mit Luft zum Ziehen, in den Grenzen der Tafel.
    void messeBereich();
    void melde();
    void frageWert(int note, bool eigener);

    core_models::Curve m_kurve;
    Angabe m_angabe;
    core_models::Curve m_vergleich;
    core_models::Scale m_vergleichSkala = core_models::Scale::Linear;
    QString m_vergleichTitel;
    double m_unten = 0.0;
    double m_oben = 1.0;
    Griff m_zug;
    bool m_bewegt = false;
    int m_zeiger = -1;  ///< die Taste unter dem Zeiger, −1 = keine
};

}  // namespace lumi::loop
