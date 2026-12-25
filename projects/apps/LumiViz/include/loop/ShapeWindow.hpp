/**
 * @file ShapeWindow.hpp
 * @brief Sound from a shape: the "Edit shape" window — draw, move, order
 *        and listen to contours and save them as a shape
 *        (docs/audio/Shape_Konzept.md §8a; stage 20a; sketch approved,
 *        Patrik S120; decisions Z1 a and Z2 a, Patrik S122)
 *
 * **Header:** "Edit shape – <Name>", next to it the location; on the right **Open SVG...**
 * and **Open image...** — still gray in stage 20a (20b, 20c). There is no Draw
 * (Z2 a): drawing is done with Pen.
 * **Canvas** (`ShapeCanvas`): the contours in their colors — checked ones
 * strong, unchecked ones thin and dashed, the start point filled.
 * Below it the tools **Pen** and **Move point**; **Bridge** and **Show
 * image** are gray (20d, 20c).
 * **Contours list:** check box, color, slot and name, the share of the round trip;
 * **Rename**, **Remove**, ↑ and ↓.
 * **Bottom:** **From image** and **Use as** gray, **Preview** with the
 * waveform of one round trip (`ShapeCourse`), **Harmonics** and **Play**.
 * **Footer:** "Used by: …", **Cancel**, **Save as...**, **Save** — as in the
 * Edit sample window: Save replaces an own shape after a confirmation and
 * is gray otherwise; Save as... creates a new own one.
 *
 * Saving uses `saveOwnDrawing` (Contour.hpp); afterwards the window
 * increments the revision of the instruments (`countInstrumentRevision`),
 * so that computed tones are created anew with the new shape. `saved` names
 * the shape the way a layer names it.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/RecordingWindow.hpp"  // ExcerptSource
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

/// The canvas: shows a drawing and accepts Pen and Move point.
/// It does not change the drawing itself — it reports what should happen.
class ShapeCanvas : public QWidget
{
    Q_OBJECT

public:
    enum class Tool
    {
        Pen,     ///< Pen: drag = freehand, click = corner point
        Move,  ///< Move point
        Bridging,   ///< Bridge: a point on one contour, then one on another (G2 a)
    };

    explicit ShapeCanvas(QWidget* parent = nullptr);
    /// The drawing that is visible (owned by the window); nullptr = none.
    void setDrawing(const shape::Drawing* drawing);
    /// The part of the drawing that fills the canvas (with the same scale in x and y).
    void setView(const QRectF& view);
    [[nodiscard]] const QRectF& view() const { return m_view; }
    void setTool(Tool tool);
    [[nodiscard]] Tool tool() const { return m_tool; }
    /// Highlight this contour (the one selected in the list); 0 = none.
    void setHighlighted(int id);
    /// The image pale in the background (Show image): `image` in its pixels, `placement`
    /// places it in the drawing; nullptr = none.
    void setImage(const QImage* image, const QTransform& placement, bool visible);
    /// Contours that are only suggested (From image without Apply live): thin and gray.
    void setPreview(std::vector<QPainterPath> preview);
    /// The jumps of the pen (One path): dashed gray with two dots.
    void setJumps(std::vector<std::pair<QPointF, QPointF>> jumps);
    /// Bridge: the first point of a bridge being created; nullopt = none.
    void setBridgingStart(std::optional<QPointF> point);

    /// A point of the drawing in the image and back.
    [[nodiscard]] QPointF inImage(QPointF point) const;
    [[nodiscard]] QPointF inDrawing(QPointF place) const;
    /// The number of drawing units one pixel makes.
    [[nodiscard]] double unitPerPoint() const;

    // --- Pen (also for tests; points in the coordinates of the drawing) ---------
    /// The contour being created; empty = none.
    [[nodiscard]] const QPainterPath& started() const { return m_started; }
    /// A click: a corner point — or, on the first point, close.
    void click(QPointF point);
    /// A freehand drag; if it ends at the first point, it closes the contour.
    void drag(const std::vector<QPointF>& tension);
    /// Close (double click, Enter). false = it does not make a contour.
    bool closePath();
    /// Discard the started contour (Esc).
    void discard();

    /// How close (in pixels) the mouse must be to a point that is to be hit.
    static constexpr double kSnapRadius = 8.0;
    /// How far (in pixels) a freehand drag may deviate after smoothing.
    static constexpr double kSmoothing = 2.0;
    /// Moved farther than this (in pixels): not a click, a drag.
    static constexpr double kDragThreshold = 4.0;

Q_SIGNALS:
    /// Pen has closed a contour.
    void contourDone(const QPainterPath& filePath);
    /// Move point: the anchor point `anchor` of the contour `id` should go to `target`.
    void anchorDragged(int id, int anchor, QPointF target);
    /// Move point: released — only now is it worth computing again.
    void anchorReleased();
    /// Pen has started or discarded something (the hint below the canvas).
    void startedChanged();
    /// Bridge: the click was here (coordinates of the drawing).
    void bridgingClicked(QPointF point);
    /// Bridge: Esc — discard the started bridge.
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
    /// The anchor point under the location (pixels): id and slot; {0, -1} = none.
    [[nodiscard]] std::pair<int, int> anchorAt(QPointF place) const;
    void updateCursor(QPointF place);
    /// The scale: pixels per unit of the drawing, and where its origin lies.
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
    // the mouse
    bool m_pressed = false;
    QPointF m_pressPlace;              ///< pixels
    std::vector<QPointF> m_drag;      ///< drawing: the drag while the button is pressed
    bool m_isDrag = false;
    QPointF m_mouse{-1.0, -1.0};      ///< pixels; < 0 = not over the canvas
    int m_dragId = 0;           ///< Move point: which contour, which point
    int m_dragAnchor = -1;
};

/// "Preview": one round trip of the pen over time — on the left the sideways
/// movement, on the right the upward one, with a tick where the next contour starts.
class ShapeCourse : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeCourse(QWidget* parent = nullptr);
    void setShape(const std::shared_ptr<const shape::ToneShape>& shape, double harmonics);
    /// The two curves, one value between −1 and 1 per position (for tests).
    [[nodiscard]] const std::vector<double>& left() const { return m_left; }
    [[nodiscard]] const std::vector<double>& right() const { return m_right; }
    /// Where a new contour starts, as a share of the round trip.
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

    /// The engine Play plays through; nullptr = none (Play is off then).
    /// It must outlive the window, or be detached beforehand with nullptr.
    void setEngine(IAudioEngine* engine);

    /// **New shape...:** an empty drawing, Pen selected.
    void beginNew();
    /// **Edit...:** open a shape the way a layer names it. false = not
    /// found or not readable; the window stays as it was.
    bool edit(const QString& soundRef);

    /// Where does the open shape come from?
    enum class Origin
    {
        New,           ///< New shape: no name yet
        Own,        ///< an own shape (`user:<name>`): Save replaces it
        Bundled,  ///< a bundled shape: read-only
        File,         ///< a `.lvcontour` in any other location: read-only
    };
    [[nodiscard]] Origin origin() const;
    /// The shape that is open; empty = a new one.
    [[nodiscard]] const QString& soundRef() const { return m_soundRef; }
    /// The drawing as it currently stands.
    [[nodiscard]] const shape::Drawing& drawing() const { return m_drawing; }
    /// Does it differ from what was opened?
    [[nodiscard]] bool changed() const { return !(m_drawing == m_template); }

    // --- what the controls trigger (also for tests) -------------------
    void setTool(ShapeCanvas::Tool tool);
    /// Add a contour (Pen has closed it); it is then selected in the list.
    /// Returns: its id; 0 = the drawing is full.
    int addContour(const QPainterPath& filePath);
    /// The check box in the list.
    void setSelected(int id, bool on);
    /// **Rename.** Empty = the name is dropped ("Contour").
    void renameTo(int id, const QString& name);
    /// **Remove.** false = it did not exist.
    bool remove(int id);
    /// **↑ / ↓:** one slot up (-1) or down (+1). false = at the edge.
    bool slide(int id, int direction);
    /// **Move point.** false = the point does not exist.
    bool moveAnchor(int id, int anchor, QPointF target);
    /// The contour selected in the list; 0 = none.
    [[nodiscard]] int current() const;
    void select(int id);
    /// **Undo** (Ctrl+Z) and **Redo** (Ctrl+Y): every step above is one.
    bool undo();
    bool redo();

    // --- Open SVG... (stage 20b; decisions S1 a, O1 a, O2 a) ------------------
    enum class InsertMode
    {
        Replace,     ///< Replace: the previous contours are dropped; the origin becomes "SVG"
        Add,  ///< Add: at the end of the list, fitted into the visible part; the origin stays
    };
    /// Take the contours of an SVG, without a dialog. With an empty drawing
    /// it is always Replace. Returns: how many were added; 0 = the SVG has no
    /// visible contour; -1 = not an SVG file or not readable. One step
    /// for Undo.
    int takeSvg(const QString& file, InsertMode kind);
    /// How many shorter contours were dropped at the last fetch (the
    /// row below the list); 0 = none.
    [[nodiscard]] int dropped() const { return m_dropped; }

    // --- Open image... and From image (stage 20c; decisions K1 a, K2 a, R1 a, R2 a) ---
    /// Take an image, without a dialog. With **Apply live** (R1 a) its contours
    /// go straight into the drawing (always Replace if it is empty; with
    /// Add fitted into the visible part); without it (R2 a) only as a preview, until
    /// `applyPreview`. Returns: how many contours were added (without Apply
    /// live: how many the preview suggests); -1 = no image.
    int takeImage(const QString& file, InsertMode kind);
    int takeImage(const QImage& image, const QString& name, InsertMode kind);
    /// Is there an image (do the From image controls have an effect)? No longer after
    /// opening a shape or New shape — the image is not in the file.
    [[nodiscard]] bool hasImage() const { return !m_imageData.isNull(); }
    /// Set the controls and detect again at once (without the pause of the controls).
    void setImageSettings(const shape::ImageSettings& settings);
    [[nodiscard]] const shape::ImageSettings& imageSettings() const { return m_imageSettings; }
    /// **Apply live** (R2 a): on = the controls replace the contours from the image; off = preview and Take contours.
    void setLive(bool on);
    [[nodiscard]] bool live() const { return m_live; }
    /// **Take contours:** apply the preview (O1 a). Returns: how many were added.
    int applyPreview(InsertMode kind);
    /// What is suggested without Apply live.
    [[nodiscard]] const shape::ImageContours& preview() const { return m_previewContours; }
    /// Does the contour come from the image, as long as it is there (do the controls replace it)?
    [[nodiscard]] bool fromImage(int id) const;
    /// Does the contour touch the edge of its image (the list shows "edge")?
    [[nodiscard]] bool atBorder(int id) const;

    // --- Use as and Bridge (stage 20d; decisions Z5 a, B1, G1 a, G2 a) ----------
    /// **Use as:** Layers, one per contour — or One path. One step for Undo.
    void setUsage(shape::Usage usage);
    /// **Jumps** (only with One path): In list order, Shortest, Drawn by hand.
    void setJumps(shape::Jumps jumps);
    /// Set a bridge by hand, without the mouse. false = the same contour, one
    /// does not exist, or it would close a ring (G2 a). Otherwise it sets
    /// Use as to One path and Jumps to Drawn by hand.
    bool setBridging(int from, QPointF fromPoint, int to, QPointF toPoint);
    /// Remove the bridge at this slot in `drawing().bridgings`.
    bool removeBridging(int slot);
    /// **Bridge** with the mouse: the first click sets the start on one
    /// contour, the second the end on another; a click on an
    /// existing bridge removes it (if none has been started).
    void bridgingClick(QPointF point);
    /// What Bridge says last (a ring is not accepted, ...).
    [[nodiscard]] const QString& bridgingMessage() const { return m_bridgingMessage; }
    /// The row below Use as: "2 contours · 2 jumps".
    [[nodiscard]] QString numbersLine() const;

    /// **Harmonics** of the Preview: 1 … `shape::kHarmonicsMax`.
    void setHarmonics(double harmonics);
    [[nodiscard]] double harmonics() const { return m_harmonics; }
    /// What the Preview shows and Play plays: all checked contours as one
    /// path; nullptr = no checked contour.
    [[nodiscard]] std::shared_ptr<const shape::ToneShape> shape() const { return m_shape; }
    /// The contour's share of the round trip (0 … 1); -1 = it does not take part.
    [[nodiscard]] double share(int id) const;
    /// **Play:** one round trip over and over, on the left the sideways movement, on the
    /// right the upward one (like Stereo XY), at `kPlayHz`. false = no engine or
    /// no checked contour.
    bool play();
    void stop();
    [[nodiscard]] bool isPlaying() const { return m_mixer != INVALID_STREAM; }
    /// What Play plays: one second, stereo, at `kPlayRate` (for tests).
    [[nodiscard]] std::vector<float> sound() const;
    static constexpr int kPlayRate = 48000;
    static constexpr int kPlayHz = 220;  ///< A3 — an integer, so that the second repeats seamlessly

    /// **Save** without a confirmation: replace the own shape that is open. Empty
    /// = no own shape open, no contour, or not writable; otherwise the
    /// ref `user:<name>` — it is also sent out as `saved`, and the
    /// window closes.
    QString save();
    /// **Save as...** without a dialog: as a new own shape under this title.
    /// Empty = no contour, the title does not yield a name, the name exists
    /// already, or not writable; otherwise like `save`.
    QString saveAs(const QString& title);
    /// The name Save as... suggests: "My shape", "My shape 2", …; for
    /// an opened shape "Heart 2", "Heart 3", …
    [[nodiscard]] QString suggestedTitle() const;
    /// The row below the name in the Save as... dialog: the resulting
    /// file — or why it is not possible this way. `possible` says whether Save is enabled.
    [[nodiscard]] static QString fileLine(const QString& title, bool* possible = nullptr);
    /// The sentence Save asks with — including the own instruments that play the
    /// shape.
    [[nodiscard]] QString replacePrompt() const;
    /// The row on the left of the footer: "Used by: …" or empty.
    [[nodiscard]] QString userLine() const;

    /// The parts (for tests).
    [[nodiscard]] ShapeCanvas* area() const { return m_canvas; }
    [[nodiscard]] ShapeCourse* history() const { return m_course; }
    [[nodiscard]] QTreeWidget* list() const { return m_list; }

Q_SIGNALS:
    /// The shape is among the own ones and has this name (`user:<name>`).
    void saved(const QString& soundRef);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUI();
    /// Before a change: remember the state for Undo.
    void remember();
    /// After a change: no longer saved, everything shown anew, Play plays the new state.
    void changedNow();
    /// Title, location, list, Preview, buttons from `m_drawing`.
    void showAll();
    /// The Harmonics control and its number.
    void showHarmonics();
    void showList();
    void showButtons();
    void computeShape();
    void askAndSave();
    void askAndSaveAs();
    /// Open SVG...: select the file; if there are contours, Replace, Add or Cancel (O1 a).
    void askForSvg();
    /// Open image...: select the file; with Apply live and existing contours Replace, Add or Cancel.
    void askForImage();
    /// Put the contours of the image into the drawing (at the end); remembers them as those from the image. Returns:
    /// how many.
    int setImageContours();
    /// The controls have moved: detect again live, otherwise the preview.
    void detectAgain();
    void computePreview();
    void showImageControls();
    QImage m_imageData;  ///< the image for detection (scaled down); empty = none
    QString m_imageName;
    QTransform m_imagePlacement;  ///< pixels of the image -> drawing
    shape::ImageSettings m_imageSettings;
    bool m_live = true;
    shape::ImageContours m_previewContours;
    std::vector<int> m_imageIds;  ///< the contours from the image (R1 a)
    std::vector<int> m_borderIds;  ///< contours that touch the edge of the image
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
    QTimer* m_imageTimer = nullptr;  ///< the controls: detect again only after a short pause
    int m_dropped = 0;
    QLabel* m_droppedLine = nullptr;
    /// Store the drawing under this name, report, close.
    QString write(const QString& name);
    /// Set the visible part so that all contours fit in with a margin.
    void fitView();
    [[nodiscard]] QTreeWidgetItem* rowOf(int id) const;

    IAudioEngine* m_engine = nullptr;
    shape::Drawing m_drawing;
    shape::Drawing m_template;  ///< as opened
    QString m_soundRef;
    bool m_saved = true;
    /// One step for Undo: the drawing and which of its contours come from the image.
    struct Revision
    {
        shape::Drawing drawing;
        std::vector<int> imageIds;
        std::vector<int> borderIds;
    };
    std::vector<Revision> m_undoStack;
    std::vector<Revision> m_before;
    void applyRevision(Revision status);
    bool m_isMoving = false;  ///< Move point: the state is remembered at the start of the drag
    double m_harmonics = 24.0;
    std::shared_ptr<const shape::ToneShape> m_shape;

    ExcerptSource m_source;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_sourceHandle = INVALID_STREAM;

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
    std::optional<std::pair<int, QPointF>> m_bridgingStart;  ///< Bridge: contour and point of the first click
    QString m_bridgingMessage;
    QLabel* m_numbers = nullptr;
    /// The contour nearest to the point, and the point on it; {0, …} = none within the snap radius.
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
