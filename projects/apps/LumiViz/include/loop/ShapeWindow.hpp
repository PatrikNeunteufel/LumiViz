/**
 * @file FormFenster.hpp
 * @brief Klang aus einer Form: das Fenster „Edit shape" — Konturen zeichnen,
 *        schieben, ordnen, anhoeren und als Form speichern
 *        (docs/audio/Shape_Konzept.md §8a; Stufe 20a; Skizze gebilligt,
 *        Patrik S120; Entscheide Z1 a und Z2 a, Patrik S122)
 *
 * **Kopf:** „Edit shape – <Name>", daneben der Ort; rechts **Open SVG...**
 * und **Open image...** — in Stufe 20a noch grau (20b, 20c). Draw gibt es
 * nicht (Z2 a): gezeichnet wird mit Pen.
 * **Zeichenflaeche** (`FormFlaeche`): die Konturen in ihren Farben — gewaehlte
 * kraeftig, nicht gewaehlte duenn und gestrichelt, der Startpunkt gefuellt.
 * Darunter die Werkzeuge **Pen** und **Move point**; **Bridge** und **Show
 * image** sind grau (20d, 20c).
 * **Liste Contours:** Haken, Farbe, Platz und Name, der Anteil am Umlauf;
 * **Rename**, **Remove**, ↑ und ↓.
 * **Unten:** **From image** und **Use as** grau, **Preview** mit dem
 * Wellenzug eines Umlaufs (`FormVerlauf`), **Harmonics** und **Play**.
 * **Fuss:** „Used by: …", **Cancel**, **Save as...**, **Save** — wie im
 * Fenster Edit sample: Save ersetzt eine eigene Form nach einer Rueckfrage und
 * ist sonst grau; Save as... legt eine neue eigene an.
 *
 * Gespeichert wird mit `speichereEigeneZeichnung` (Kontur.hpp); danach zaehlt
 * das Fenster die Fassung der Instrumente weiter (`zaehleInstrumentFassung`),
 * damit gerechnete Toene mit der neuen Form neu entstehen. `gespeichert` nennt
 * die Form, wie eine Schicht sie nennt.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/RecordingWindow.hpp"  // AusschnittQuelle
#include "shape/ImageContours.hpp"
#include "shape/Contour.hpp"
#include "shape/ToneShape.hpp"

#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QTransform>
#include <QString>
#include <QWidget>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSlider;
class QToolButton;
class QTreeWidget;
class QTimer;
class QTreeWidgetItem;

namespace lumi::loop
{

/// Die Zeichenflaeche: zeigt eine Zeichnung und nimmt Pen und Move point an.
/// Sie aendert die Zeichnung nicht selbst — sie meldet, was geschehen soll.
class ShapeCanvas : public QWidget
{
    Q_OBJECT

public:
    enum class Tool
    {
        Pen,     ///< Pen: ziehen = frei Hand, Klick = Eckpunkt
        Move,  ///< Move point
        Bridging,   ///< Bridge: ein Punkt auf einer Kontur, dann einer auf einer anderen (G2 a)
    };

    explicit ShapeCanvas(QWidget* parent = nullptr);
    /// Die Zeichnung, die zu sehen ist (gehoert dem Fenster); nullptr = keine.
    void setDrawing(const shape::Drawing* drawing);
    /// Der Ausschnitt der Zeichnung, der die Flaeche fuellt (mit gleichem Mass in x und y).
    void setView(const QRectF& view);
    [[nodiscard]] const QRectF& view() const { return m_view; }
    void setTool(Tool tool);
    [[nodiscard]] Tool tool() const { return m_tool; }
    /// Diese Kontur hervorheben (die in der Liste gewaehlte); 0 = keine.
    void setHighlighted(int id);
    /// Das Bild blass im Hintergrund (Show image): `bild` in seinen Punkten, `lage`
    /// legt es in die Zeichnung; nullptr = keins.
    void setImage(const QImage* image, const QTransform& placement, bool visible);
    /// Konturen, die nur vorgeschlagen sind (From image ohne Apply live): duenn und grau.
    void setPreview(std::vector<QPainterPath> preview);
    /// Die Spruenge des Stifts (One path): grau gestrichelt mit zwei Punkten.
    void setJumps(std::vector<std::pair<QPointF, QPointF>> jumps);
    /// Bridge: der erste Punkt einer Bruecke, die gerade entsteht; nullopt = keiner.
    void setBridgingStart(std::optional<QPointF> point);

    /// Ein Punkt der Zeichnung im Bild und zurueck.
    [[nodiscard]] QPointF inImage(QPointF point) const;
    [[nodiscard]] QPointF inDrawing(QPointF place) const;
    /// So viele Einheiten der Zeichnung macht ein Bildpunkt.
    [[nodiscard]] double unitPerPoint() const;

    // --- Pen (auch fuer Tests; Punkte in den Koordinaten der Zeichnung) ---------
    /// Die Kontur, die gerade entsteht; leer = keine.
    [[nodiscard]] const QPainterPath& started() const { return m_started; }
    /// Ein Klick: ein Eckpunkt — oder, auf dem ersten Punkt, schliessen.
    void click(QPointF point);
    /// Ein Zug frei Hand; endet er am ersten Punkt, schliesst er die Kontur.
    void drag(const std::vector<QPointF>& tension);
    /// Schliessen (Doppelklick, Enter). false = daraus wird keine Kontur.
    bool closePath();
    /// Die angefangene Kontur verwerfen (Esc).
    void discard();

    /// So nah (in Bildpunkten) muss die Maus an einem Punkt sein, der getroffen werden soll.
    static constexpr double kSnapRadius = 8.0;
    /// So weit (in Bildpunkten) darf ein Zug frei Hand nach dem Glaetten abweichen.
    static constexpr double kSmoothing = 2.0;
    /// Weiter als das (in Bildpunkten) bewegt: kein Klick, ein Zug.
    static constexpr double kDragThreshold = 4.0;

Q_SIGNALS:
    /// Pen hat eine Kontur geschlossen.
    void contourDone(const QPainterPath& filePath);
    /// Move point: der Ankerpunkt `anker` der Kontur `kennung` soll nach `ziel`.
    void anchorDragged(int id, int anchor, QPointF target);
    /// Move point: losgelassen — erst jetzt lohnt es, neu zu rechnen.
    void anchorReleased();
    /// Pen hat etwas angefangen oder verworfen (der Hinweis unter der Flaeche).
    void startedChanged();
    /// Bridge: hier wurde geklickt (Koordinaten der Zeichnung).
    void bridgingClicked(QPointF point);
    /// Bridge: Esc — die angefangene Bruecke verwerfen.
    void bridgingDiscarded();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    /// Der Ankerpunkt unter dem Ort (Bildpunkte): Kennung und Platz; {0, -1} = keiner.
    [[nodiscard]] std::pair<int, int> anchorAt(QPointF place) const;
    void updateCursor(QPointF place);
    /// Das Mass: Bildpunkte je Einheit der Zeichnung, und wo ihr Ursprung liegt.
    [[nodiscard]] double mass() const;

    const shape::Drawing* m_drawing = nullptr;
    const QImage* m_image = nullptr;
    QTransform m_imagePlacement;
    bool m_showImage = true;
    std::vector<QPainterPath> m_preview;
    std::vector<std::pair<QPointF, QPointF>> m_jumps;
    std::optional<QPointF> m_bridgingStart;
    QRectF m_view{0.0, 0.0, 200.0, 200.0};
    Tool m_tool = Tool::Pen;
    int m_highlighted = 0;
    QPainterPath m_started;
    // die Maus
    bool m_pressed = false;
    QPointF m_pressPlace;              ///< Bildpunkte
    std::vector<QPointF> m_drag;      ///< Zeichnung: der Zug, solange gedrueckt
    bool m_isDrag = false;
    QPointF m_mouse{-1.0, -1.0};      ///< Bildpunkte; < 0 = nicht ueber der Flaeche
    int m_dragId = 0;           ///< Move point: welche Kontur, welcher Punkt
    int m_dragAnchor = -1;
};

/// „Preview": ein Umlauf des Stifts ueber der Zeit — links die Bewegung zur
/// Seite, rechts die nach oben, mit einem Strich, wo die naechste Kontur beginnt.
class ShapeCourse : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeCourse(QWidget* parent = nullptr);
    void setForm(const std::shared_ptr<const shape::ToneShape>& form, double harmonics);
    /// Die beiden Kurven, je ein Wert zwischen −1 und 1 je Stelle (fuer Tests).
    [[nodiscard]] const std::vector<double>& left() const { return m_left; }
    [[nodiscard]] const std::vector<double>& right() const { return m_right; }
    /// Wo eine neue Kontur beginnt, als Anteil des Umlaufs.
    [[nodiscard]] const std::vector<double>& limits() const { return m_limits; }
    [[nodiscard]] QSize sizeHint() const override { return {240, 90}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> m_left;
    std::vector<double> m_right;
    std::vector<double> m_limits;
};

class ShapeWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeWindow(QWidget* parent = nullptr);
    ~ShapeWindow() override;

    /// Die Engine, ueber die Play spielt; nullptr = keine (Play ist dann aus).
    /// Sie muss das Fenster ueberleben, oder vorher mit nullptr abgemeldet werden.
    void setEngine(IAudioEngine* engine);

    /// **New shape...:** eine leere Zeichnung, Pen gewaehlt.
    void beginNew();
    /// **Edit...:** eine Form oeffnen, wie eine Schicht sie nennt. false = nicht
    /// gefunden oder nicht lesbar; das Fenster bleibt, wie es war.
    bool edit(const QString& soundRef);

    /// Woher stammt, was offen ist?
    enum class Origin
    {
        New,           ///< New shape: noch ohne Namen
        Own,        ///< eine eigene Form (`user:<name>`): Save ersetzt sie
        Bundled,  ///< eine mitgelieferte Form: schreibgeschuetzt
        File,         ///< eine `.lvcontour` an freiem Ort: schreibgeschuetzt
    };
    [[nodiscard]] Origin origin() const;
    /// Die Form, die offen ist; leer = eine neue.
    [[nodiscard]] const QString& soundRef() const { return m_soundRef; }
    /// Die Zeichnung, wie sie gerade steht.
    [[nodiscard]] const shape::Drawing& drawing() const { return m_drawing; }
    /// Weicht sie von dem ab, was geoeffnet wurde?
    [[nodiscard]] bool changed() const { return !(m_drawing == m_template); }

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    void setTool(ShapeCanvas::Tool tool);
    /// Eine Kontur dazu (Pen hat sie geschlossen); sie ist danach in der Liste
    /// gewaehlt. Zurueck: ihre Kennung; 0 = die Zeichnung ist voll.
    int addContour(const QPainterPath& filePath);
    /// Der Haken in der Liste.
    void setSelected(int id, bool an);
    /// **Rename.** Leer = der Name faellt weg („Contour").
    void renameTo(int id, const QString& name);
    /// **Remove.** false = es gab sie nicht.
    bool remove(int id);
    /// **↑ / ↓:** einen Platz hinauf (-1) oder hinunter (+1). false = am Rand.
    bool slide(int id, int direction);
    /// **Move point.** false = es gibt den Punkt nicht.
    bool moveAnchor(int id, int anchor, QPointF target);
    /// Die in der Liste gewaehlte Kontur; 0 = keine.
    [[nodiscard]] int current() const;
    void select(int id);
    /// **Undo** (Ctrl+Z) und **Redo** (Ctrl+Y): jeder Schritt oben ist einer.
    bool undo();
    bool redo();

    // --- Open SVG... (Stufe 20b; Entscheide S1 a, O1 a, O2 a) ------------------
    enum class InsertMode
    {
        Replace,     ///< Replace: die bisherigen Konturen fallen weg; die Herkunft wird „SVG"
        Add,  ///< Add: ans Ende der Liste, eingepasst in den Ausschnitt; die Herkunft bleibt
    };
    /// Die Konturen eines SVG nehmen, ohne Dialog. Bei einer leeren Zeichnung
    /// gilt immer Ersetzen. Zurueck: so viele kamen dazu; 0 = das SVG hat keine
    /// sichtbare Kontur; -1 = keine SVG-Datei oder nicht lesbar. Ein Schritt
    /// fuer Undo.
    int takeSvg(const QString& file, InsertMode art);
    /// So viele kuerzere Konturen sind beim letzten Holen weggefallen (die
    /// Zeile unter der Liste); 0 = keine.
    [[nodiscard]] int dropped() const { return m_dropped; }

    // --- Open image... und From image (Stufe 20c; Entscheide K1 a, K2 a, R1 a, R2 a) ---
    /// Ein Bild nehmen, ohne Dialog. Mit **Apply live** (R1 a) kommen seine
    /// Konturen gleich in die Zeichnung (bei einer leeren immer Ersetzen; bei
    /// Add eingepasst in den Ausschnitt); ohne (R2 a) nur als Vorschau, bis
    /// `uebernimmVorschau`. Zurueck: so viele Konturen kamen dazu (ohne Apply
    /// live: so viele schlaegt die Vorschau vor); -1 = kein Bild.
    int takeImage(const QString& file, InsertMode art);
    int takeImage(const QImage& image, const QString& name, InsertMode art);
    /// Ist ein Bild da (die Regler von From image wirken)? Nach dem Oeffnen einer
    /// Form oder New shape nicht mehr — das Bild steht nicht in der Datei.
    [[nodiscard]] bool hasImage() const { return !m_imageData.isNull(); }
    /// Die Regler setzen und gleich neu erkennen (ohne die Pause der Regler).
    void setImageSettings(const shape::ImageSettings& settings);
    [[nodiscard]] const shape::ImageSettings& imageSettings() const { return m_imageSettings; }
    /// **Apply live** (R2 a): an = die Regler ersetzen die Konturen aus dem Bild; aus = Vorschau und Take contours.
    void setLive(bool an);
    [[nodiscard]] bool live() const { return m_live; }
    /// **Take contours:** die Vorschau uebernehmen (O1 a). Zurueck: so viele kamen dazu.
    int applyPreview(InsertMode art);
    /// Was ohne Apply live vorgeschlagen ist.
    [[nodiscard]] const shape::ImageContours& preview() const { return m_previewContours; }
    /// Stammt die Kontur aus dem Bild, solange es da ist (die Regler ersetzen sie)?
    [[nodiscard]] bool fromImage(int id) const;
    /// Stoesst die Kontur an den Rand ihres Bilds (die Liste zeigt „edge")?
    [[nodiscard]] bool atBorder(int id) const;

    // --- Use as und Bridge (Stufe 20d; Entscheide Z5 a, B1, G1 a, G2 a) ----------
    /// **Use as:** Layers, one per contour — oder One path. Ein Schritt fuer Undo.
    void setUsage(shape::Usage usage);
    /// **Jumps** (nur bei One path): In list order, Shortest, Drawn by hand.
    void setJumps(shape::Jumps jumps);
    /// Eine Bruecke von Hand setzen, ohne Maus. false = dieselbe Kontur, eine
    /// gibt es nicht, oder sie schloesse einen Ring (G2 a). Sonst stellt sie
    /// Use as auf One path und Jumps auf Drawn by hand.
    bool setBridging(int from, QPointF fromPoint, int to, QPointF toPoint);
    /// Die Bruecke an diesem Platz in `zeichnung().bruecken` entfernen.
    bool removeBridging(int slot);
    /// **Bridge** mit der Maus: der erste Klick setzt den Anfang auf eine
    /// Kontur, der zweite das Ende auf eine andere; ein Klick auf eine
    /// bestehende Bruecke entfernt sie (ohne angefangene).
    void bridgingClick(QPointF point);
    /// Was Bridge zuletzt sagt (ein Ring wird nicht angenommen, ...).
    [[nodiscard]] const QString& bridgingMessage() const { return m_bridgingMessage; }
    /// Die Zeile unter Use as: „2 contours · 2 jumps".
    [[nodiscard]] QString numbersLine() const;

    /// **Harmonics** der Preview: 1 … `shape::kHarmonischeMax`.
    void setHarmonics(double harmonics);
    [[nodiscard]] double harmonics() const { return m_harmonics; }
    /// Was die Preview zeigt und Play spielt: alle Konturen mit Haken als ein
    /// Pfad; nullptr = keine Kontur mit Haken.
    [[nodiscard]] std::shared_ptr<const shape::ToneShape> form() const { return m_form; }
    /// Der Anteil der Kontur am Umlauf (0 … 1); -1 = sie spielt nicht mit.
    [[nodiscard]] double share(int id) const;
    /// **Play:** einen Umlauf immer wieder, links die Bewegung zur Seite, rechts
    /// die nach oben (wie Stereo XY), bei `kPlayHz`. false = keine Engine oder
    /// keine Kontur mit Haken.
    bool play();
    void stop();
    [[nodiscard]] bool isPlaying() const { return m_mixer != INVALID_STREAM; }
    /// Was Play spielt: eine Sekunde, Stereo, bei `kPlayRate` (fuer Tests).
    [[nodiscard]] std::vector<float> sound() const;
    static constexpr int kPlayRate = 48000;
    static constexpr int kPlayHz = 220;  ///< A3 — ganzzahlig, damit die Sekunde nahtlos wiederholt

    /// **Save** ohne Rueckfrage: die eigene Form ersetzen, die offen ist. Leer
    /// = keine eigene offen, keine Kontur, oder nicht zu schreiben; sonst die
    /// Nennung `user:<name>` — sie geht auch als `gespeichert` hinaus, und das
    /// Fenster schliesst.
    QString save();
    /// **Save as...** ohne Dialog: als neue eigene Form unter diesem Titel.
    /// Leer = keine Kontur, aus dem Titel wird kein Name, den Namen gibt es
    /// schon, oder nicht zu schreiben; sonst wie `speichere`.
    QString saveAs(const QString& title);
    /// Was Save as... als Namen vorschlaegt: „My shape", „My shape 2", …; fuer
    /// eine geoeffnete Form „Heart 2", „Heart 3", …
    [[nodiscard]] QString suggestedTitle() const;
    /// Die Zeile unter dem Namen im Dialog von Save as...: die Datei, die
    /// daraus wird — oder warum es so nicht geht. `geht` sagt, ob Save an ist.
    [[nodiscard]] static QString fileLine(const QString& title, bool* possible = nullptr);
    /// Der Satz, mit dem Save nachfragt — mit den eigenen Instrumenten, die die
    /// Form spielen.
    [[nodiscard]] QString replacePrompt() const;
    /// Die Zeile links im Fuss: „Used by: …" oder leer.
    [[nodiscard]] QString userLine() const;

    /// Die Teile (fuer Tests).
    [[nodiscard]] ShapeCanvas* area() const { return m_canvas; }
    [[nodiscard]] ShapeCourse* history() const { return m_course; }
    [[nodiscard]] QTreeWidget* list() const { return m_list; }

Q_SIGNALS:
    /// Die Form liegt bei den eigenen und heisst so (`user:<name>`).
    void saved(const QString& soundRef);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUI();
    /// Vor einer Aenderung: den Stand fuer Undo merken.
    void remember();
    /// Nach einer Aenderung: nicht mehr gesichert, alles neu gezeigt, Play spielt das Neue.
    void changedNow();
    /// Titel, Ort, Liste, Preview, Knoepfe aus `m_zeichnung`.
    void showAll();
    /// Der Regler Harmonics und seine Zahl.
    void showHarmonics();
    void showList();
    void showButtons();
    void computeShape();
    void askAndSave();
    void askAndSaveAs();
    /// Open SVG...: die Datei waehlen, bei vorhandenen Konturen Replace, Add oder Cancel (O1 a).
    void askForSvg();
    /// Open image...: die Datei waehlen; mit Apply live und vorhandenen Konturen Replace, Add oder Cancel.
    void askForImage();
    /// Die Konturen des Bilds in die Zeichnung (ans Ende); merkt sie als die aus dem Bild. Zurueck: so viele.
    int setImageContours();
    /// Die Regler haben sich bewegt: live neu erkennen, sonst die Vorschau.
    void detectAgain();
    void computePreview();
    void showImageControls();
    QImage m_imageData;  ///< das Bild zum Erkennen (verkleinert); leer = keins
    QString m_imageName;
    QTransform m_imagePlacement;  ///< Punkte des Bilds -> Zeichnung
    shape::ImageSettings m_imageSettings;
    bool m_live = true;
    shape::ImageContours m_previewContours;
    std::vector<int> m_imageIds;  ///< die Konturen aus dem Bild (R1 a)
    std::vector<int> m_borderIds;  ///< Konturen, die an den Bildrand stossen
    QGroupBox* m_fromImage = nullptr;
    QComboBox* m_division = nullptr;
    QSlider* m_steps = nullptr;
    QSlider* m_smoothing = nullptr;
    QSlider* m_minimum = nullptr;
    QSlider* m_detail = nullptr;
    QLabel* m_stepsValue = nullptr;
    QLabel* m_smoothingValue = nullptr;
    QLabel* m_minimumValue = nullptr;
    QLabel* m_detailValue = nullptr;
    QCheckBox* m_liveCheckBox = nullptr;
    QPushButton* m_take = nullptr;
    QCheckBox* m_showImage = nullptr;
    QTimer* m_imageTimer = nullptr;  ///< die Regler: erst nach einer kurzen Pause neu erkennen
    int m_dropped = 0;
    QLabel* m_droppedLine = nullptr;
    /// Die Zeichnung unter diesem Namen ablegen, melden, schliessen.
    QString write(const QString& name);
    /// Den Ausschnitt so legen, dass alle Konturen mit Rand hineinpassen.
    void fitView();
    [[nodiscard]] QTreeWidgetItem* rowOf(int id) const;

    IAudioEngine* m_engine = nullptr;
    shape::Drawing m_drawing;
    shape::Drawing m_template;  ///< wie geoeffnet
    QString m_soundRef;
    bool m_saved = true;
    /// Ein Schritt fuer Undo: die Zeichnung und welche ihrer Konturen aus dem Bild stammen.
    struct Revision
    {
        shape::Drawing drawing;
        std::vector<int> imageIds;
        std::vector<int> borderIds;
    };
    std::vector<Revision> m_undoStack;
    std::vector<Revision> m_before;
    void applyRevision(Revision status);
    bool m_isMoving = false;  ///< Move point: der Stand ist zu Beginn des Ziehens gemerkt
    double m_harmonics = 24.0;
    std::shared_ptr<const shape::ToneShape> m_form;

    ExcerptSource m_source;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_quellHandle = INVALID_STREAM;

    QLabel* m_position = nullptr;
    QPushButton* m_svg = nullptr;
    QPushButton* m_image = nullptr;
    ShapeCanvas* m_canvas = nullptr;
    QToolButton* m_pen = nullptr;
    QToolButton* m_move = nullptr;
    QToolButton* m_bridging = nullptr;
    QLabel* m_hint = nullptr;
    QTreeWidget* m_list = nullptr;
    QLabel* m_listHeader = nullptr;
    QPushButton* m_rename = nullptr;
    QPushButton* m_removeButton = nullptr;
    QPushButton* m_up = nullptr;
    QPushButton* m_down = nullptr;
    std::optional<std::pair<int, QPointF>> m_bridgingStart;  ///< Bridge: Kontur und Punkt des ersten Klicks
    QString m_bridgingMessage;
    QLabel* m_numbers = nullptr;
    /// Die Kontur, die dem Punkt am naechsten liegt, und der Punkt auf ihr; {0, …} = keine im Fangkreis.
    [[nodiscard]] std::pair<int, QPointF> contourAt(QPointF point) const;
    QRadioButton* m_usageLayers = nullptr;
    QRadioButton* m_usagePath = nullptr;
    QComboBox* m_jumps = nullptr;
    ShapeCourse* m_course = nullptr;
    QSlider* m_harmonicsControl = nullptr;
    QLabel* m_harmonicsValue = nullptr;
    QPushButton* m_play = nullptr;
    QLabel* m_users = nullptr;
    QPushButton* m_saveAs = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_publish = nullptr;
};

}  // namespace lumi::loop
