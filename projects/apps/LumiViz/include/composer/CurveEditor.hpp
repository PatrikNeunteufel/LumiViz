/**
 * @file KurvenEditor.hpp
 * @brief Composer: das Fenster Curve Editor — die Form einer Blende oder eines
 *        Stuecks zeichnen, aus Presets laden, als Preset speichern
 *        (docs/ui/Composer_Konzept.md §9, Stufe C4 Teil 2)
 *
 * **Formflaeche:** die Form in Anteilen (x 0…1 ueber die Weite, y = Pegel).
 * Punkte ziehen, Doppelklick setzt einen neuen Punkt oder nimmt einen weg,
 * Rechtsklick waehlt die Form des Abschnitts; ein Bézier-Abschnitt zeigt zwei
 * Anfasser. Die Flaeche kennt keine Zeit.
 *
 * **KurvenFenster:** ein eigenes, nicht modales Fenster (Entscheid Patrik S96,
 * Rueckfrage 2: a). Oben die Preset-Zeile, in der Mitte die Formflaeche, unten
 * die Parameter des Teils am Clip — Dauer bzw. Lage, Weite und „Flipped" —
 * und der Grundpegel des Clips. Das Fenster aendert nichts selbst: es meldet
 * den geaenderten Clip, das Composer-Panel fuehrt ihn ueber Undo aus und zeigt
 * dem Fenster danach den neuen Stand.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`. Keine
 * Naht — das Fenster gehoert dem Composer-Panel.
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

    /// Die Form, die gezeigt wird; eine laufende Bewegung der Maus endet.
    void setForm(const LevelShape& form);
    [[nodiscard]] const LevelShape& form() const { return m_form; }
    /// Die Flaeche zeigt die Wirkung am Clip (Entscheid Patrik S96): `rueckwaerts`
    /// = als Ausblendung, an der y-Achse gespiegelt; `gekippt` = oben und unten
    /// getauscht. Die Form selbst bleibt, wie sie ist — nur die Ansicht wechselt.
    void setView(bool backward, bool flipped);
    [[nodiscard]] bool backward() const { return m_backward; }
    [[nodiscard]] bool flipped() const { return m_flipped; }
    /// Aus: nur ansehen.
    void setEditable(bool an);
    [[nodiscard]] bool editable() const { return m_editable; }

    // --- Schritte (auch fuer Tests); jeder meldet `geaendert` ----------------
    /// Einen Punkt setzen; er uebernimmt die Form des Abschnitts, in den er faellt.
    void insertPoint(double x, double y);
    /// Einen Punkt wegnehmen — nicht den ersten, nicht den letzten.
    void deletePoint(int point);
    /// Die Form des Abschnitts, der bei `punkt` beginnt.
    void setSectionShape(int point, CurveShape form);

    // --- Geometrie (auch fuer Tests) ----------------------------------------
    /// Wo der Punkt (x, y) DER FORM auf der Flaeche liegt — in der Ansicht.
    [[nodiscard]] QPoint placeOf(double x, double y) const;
    [[nodiscard]] QPoint pointPlace(int point) const;
    /// Einer der zwei Bézier-Anfasser (`nr` 0 oder 1) des Abschnitts, der bei
    /// `punkt` beginnt; (-1,-1) = der Abschnitt ist keine Bézier-Kurve.
    [[nodiscard]] QPoint handlePlace(int point, int nr) const;
    /// Der Punkt unter `ort`, -1 = keiner.
    [[nodiscard]] int pointAt(QPoint place) const;
    [[nodiscard]] int selectedPoint() const { return m_selected; }

Q_SIGNALS:
    /// Ein Schritt ist fertig (Maus losgelassen, Punkt gesetzt, Form gewaehlt).
    void changed(const lumi::composer::LevelShape& form, const QString& was);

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
    /// Der Abschnitt, in den `x` faellt: der Punkt, bei dem er beginnt.
    [[nodiscard]] int sectionAt(double x) const;
    /// Darf der Punkt in dieser Richtung bewegt werden?
    [[nodiscard]] bool isFixedX(int point) const;
    [[nodiscard]] bool isFixedY(int point) const;

    LevelShape m_form;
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
    int m_dragHandleIndex = 0;       ///< welcher Anfasser
    bool m_moved = false;
    LevelShape m_beforeDrag;
};

class CurveWindow : public QWidget
{
    Q_OBJECT

public:
    explicit CurveWindow(QWidget* parent = nullptr);

    /// Das Teil eines Clips zeigen. `clip` nullptr oder ein Teil, das der Clip
    /// nicht hat: das Fenster ist leer und sagt, wie man eine Kurve oeffnet.
    void showState(const VisualClip* clip, Part part, const QString& name, bool editable);
    [[nodiscard]] Part part() const { return m_part; }
    [[nodiscard]] bool hasCurve() const { return m_hasValue; }
    [[nodiscard]] ShapeCanvas* area() const { return m_canvas; }

    // --- Presets (auch fuer Tests) -------------------------------------------
    /// Die Form eines Presets dieser Art laden. false = gibt es nicht.
    bool loadPreset(const QString& name);
    /// Die gezeigte Form als eigenes Preset speichern.
    bool savePreset(const QString& name);
    /// Das eigene Preset loeschen. false = mitgeliefert oder gibt es nicht.
    bool deletePreset(const QString& name);

Q_SIGNALS:
    /// Der Clip mit der Aenderung — das Panel fuehrt sie aus.
    void clipChanged(const lumi::composer::VisualClip& clip, const QString& was);

private:
    void setupUI();
    /// Die Liste der Presets neu lesen und das waehlen, das der Form gleicht.
    void showPresets();
    /// Die Felder unten aus `m_clip`.
    void showValues();
    [[nodiscard]] LevelShape* form();
    [[nodiscard]] FormArt art() const;
    /// Eine Aenderung an Dauer, Weite oder Lage: erst den sichtbaren Stand
    /// festschreiben (Entscheid Patrik S96), dann `tu`, dann melden.
    template <typename Tu>
    void changeValue(const QString& was, Tu tu);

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
    QLabel* m_view = nullptr;        ///< sagt, wenn die Flaeche gespiegelt zeigt
    QLabel* m_durationTitle = nullptr;
    QDoubleSpinBox* m_duration = nullptr;  ///< Dauer der Blende bzw. Weite des Stuecks
    QLabel* m_now = nullptr;          ///< „now 2.1 s", wenn das Teil gestaucht ist
    QLabel* m_placementTitle = nullptr;
    QDoubleSpinBox* m_placement = nullptr;
    QCheckBox* m_flipped = nullptr;
    QDoubleSpinBox* m_base = nullptr;
};

}  // namespace lumi::composer
