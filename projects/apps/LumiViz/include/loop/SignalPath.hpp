/**
 * @file SignalWeg.hpp
 * @brief Loop: die Zeile „Signal path" — der Weg des Tons als Reihe von
 *        Kaesten (docs/audio/Loop_Konzept.md §4j, Stufe 16c; Skizze gebilligt,
 *        Patrik S118, Entscheid S1 a)
 *
 * Von links nach rechts Kaesten, mit Pfeilen verbunden: vorn und hinten je ein
 * fester (im Creator Source und Level), dazwischen die Bausteine, vor dem
 * letzten der Knopf **+ Add**. Jeder Kasten traegt einen Namen und eine Zeile
 * Kurzwert. Ein Klick waehlt einen Kasten, Ziehen ordnet die Bausteine um.
 * Passt die Reihe nicht in die Breite, bricht sie in eine weitere Zeile um.
 *
 * Das Widget kennt weder Schicht noch Clip: wer es benutzt, nennt ihm die
 * Kaesten und hoert auf seine Signale — der Creator fuer die Schicht, das
 * Fenster Clip effects fuer den Clip (Stufe 16d).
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

/// Ein Kasten der Zeile.
struct PathBox
{
    QString title;             ///< „Filter"
    QString value;              ///< die Zeile darunter: „High-pass ×2.3"
    bool dashed = false;  ///< gestrichelt umrandet: es gibt ihn genau einmal (Envelope)
    bool matt = false;         ///< grau geschrieben: er tut gerade nichts (ausgeschaltet, uebersprungen)
    QString help;             ///< Tooltip; leer = der allgemeine
    /// Der Kasten steht fuer mehrere, die nicht in allem gleich sind (Clip
    /// effects mit mehreren Clips; Befund Patrik S119, Entscheide X5 a und
    /// X5b a): seine Flaeche ist bernsteinfarben getoent
    /// (`SignalWeg::abweichFlaeche`), sein Kurzwert steht in
    /// `abweichSchrift`; der Rand bleibt frei fuer die Wahl. Das Zeichen im
    /// Kurzwert setzt, wer ihn nennt.
    bool deviates = false;

    [[nodiscard]] bool operator==(const PathBox&) const = default;
};

class SignalPath : public QWidget
{
    Q_OBJECT

public:
    explicit SignalPath(QWidget* parent = nullptr);

    /// Die Kaesten setzen: der erste und der letzte sind fest (grau hinterlegt,
    /// lassen sich nicht ziehen), die dazwischen sind die Bausteine. `gewaehlt`
    /// ist der Platz des gewaehlten Kastens (-1 = keiner). `addText` steht auf
    /// dem Knopf vor dem letzten Kasten; `addMoeglich` = false zeigt ihn grau.
    void setBoxes(std::vector<PathBox> boxes, int selected, bool addPossible, const QString& addText);
    [[nodiscard]] const std::vector<PathBox>& boxes() const { return m_boxes; }
    /// Nur den Kurzwert eines Kastens neu setzen — fuer einen Wert, der sich laufend aendert
    /// (die Spitze im Kasten Out), ohne Auswahl und Zug anzufassen.
    void setBoxValue(int slot, const QString& value);
    [[nodiscard]] int selected() const { return m_selected; }
    [[nodiscard]] bool addPossible() const { return m_addPossible; }
    [[nodiscard]] const QString& addText() const { return m_addText; }

    /// Wo ein Kasten steht, und wo der Knopf Add.
    [[nodiscard]] QRect boxRect(int slot) const;
    [[nodiscard]] QRect addRect() const;
    /// Der Kasten unter einem Punkt; -1 = keiner.
    [[nodiscard]] int boxAt(QPoint place) const;
    /// Laesst sich dieser Kasten ziehen? Der erste und der letzte nicht.
    [[nodiscard]] bool draggable(int slot) const;
    /// So viele Zeilen braucht die Reihe in der heutigen Breite.
    [[nodiscard]] int rows() const { return m_rows; }

    /// Der Ton fuer „weicht ab": Bernstein, im dunklen Design heller.
    [[nodiscard]] static QColor deviationColor(const QPalette& colors);
    /// Die Flaeche eines Kastens, der abweicht: sein Grund, in diesem Ton getoent.
    [[nodiscard]] static QColor deviationArea(const QPalette& colors);
    /// Die Schrift seines Kurzwerts — auf der getoenten Flaeche gut zu lesen.
    [[nodiscard]] static QColor deviationText(const QPalette& colors);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    /// Ein Kasten wurde angeklickt.
    void selectedChanged(int slot);
    /// Ein Baustein wurde gezogen: er soll von `von` an den Platz `nach`
    /// (beides Plaetze unter den Kaesten, die festen mitgezaehlt).
    void shifted(int from, int to);
    /// Der Knopf Add wurde gedrueckt; `unten` ist die Stelle fuer ein Menue.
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
    /// Kaesten und Knopf in die Breite legen; die Hoehe folgt der Zahl der Zeilen.
    void arrangeBoxes();
    /// Der Platz, an den ein gezogener Baustein unter diesem Punkt kaeme.
    [[nodiscard]] int targetAt(QPoint place) const;
    void showCursor(QPoint place);
    [[nodiscard]] QFont titleFont() const;  ///< fett: der Name eines Kastens
    [[nodiscard]] QFont valueFont() const;   ///< etwas kleiner: sein Kurzwert

    std::vector<PathBox> m_boxes;
    std::vector<QRect> m_rects;  ///< je Kasten
    QRect m_add;
    int m_selected = -1;
    bool m_addPossible = true;
    QString m_addText;
    int m_rows = 1;

    int m_pressed = -1;  ///< der Kasten unter der gedrueckten Maus
    QPoint m_pressPlace;
    bool m_isDragging = false;
    int m_target = -1;       ///< waehrend des Ziehens: hierhin kaeme er
};

}  // namespace lumi::loop
