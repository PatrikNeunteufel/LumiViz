/**
 * @file Axis.hpp
 * @brief The shared base of the axes with ruler, rows and playhead:
 *        scale, zoom, scrolling, mouse wheel, panning, following (S109)
 *
 * Extracted from the `Timeline` of the Composer (built there in S102,
 * Patrik's decisions ZO1 to ZO9), so that the Loop panel gets the same operation
 * (Patrik's decision, S109, W1 b). The base works in a
 * **neutral integer unit** — in the Composer the millisecond — and knows
 * neither composition nor loop: what lies in the rows is drawn and operated by
 * the derived axis.
 *
 * Structure of the window: at the top the ruler (stays put when scrolling), at the left the
 * column of row names (stays put when scrolling horizontally). Below the
 * ruler there can be **header rows** (in the Composer the four master rows),
 * lower than a row; they carry negative row numbers. Below them the
 * rows from 0 on.
 */
#pragma once

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <cstdint>
#include <functional>

class QMenu;
class QPainter;
class QScrollBar;
class QWheelEvent;

namespace lumi::ui
{

class Axis : public QWidget
{
    Q_OBJECT

public:
    /// `headerRows`: this many header rows lie below the ruler.
    /// `finestPerPixel`: the finest scale, in units per pixel.
    explicit Axis(int headerRows, double finestPerPixel, QWidget* parent = nullptr);

    /// Set the playhead; with following on, the visible section follows it.
    void setPosition(std::int64_t position);
    /// The position at which the playhead is currently drawn.
    [[nodiscard]] std::int64_t position() const { return m_position; }

    // --- Geometry (also for tests) ----------------------------------------
    [[nodiscard]] int xOf(std::int64_t position) const;
    [[nodiscard]] std::int64_t positionOf(int x) const;
    /// Center of the row (0 = the topmost row below the header rows).
    [[nodiscard]] int yOfRow(int row) const;

    static constexpr int kHeaderWidth = 96;   ///< Column with the row names — the default of `headerWidth()`
    static constexpr int kBorder = 10;         ///< free space to the right of the end
    static constexpr int kRulerHeight = 24;
    static constexpr int kRowHeight = 36;

    /// The width of the column with the row names. A derived class can make it wider (the Loop
    /// panel carries the fader there, stage 27e-2); the Composer stays at `kHeaderWidth`.
    [[nodiscard]] virtual int headerWidth() const { return kHeaderWidth; }

    [[nodiscard]] int headerRows() const { return m_headerRows; }
    /// Top edge and height of a row; negative = a header row below the
    /// ruler (the topmost carries `-headerRows()`). In the window, i.e. shifted up
    /// by `rollY`: a row can lie under the ruler or below the edge.
    /// The constants above apply to the unscrolled axis
    /// at normal height (100 %).
    [[nodiscard]] int rowTop(int row) const
    {
        return (row < 0 ? kRulerHeight + (row + m_headerRows) * headerRowHeight()
                          : kRulerHeight + m_headerRows * headerRowHeight() + row * channelHeight()) -
               m_rollY;
    }
    [[nodiscard]] int rowHeight(int row) const { return row < 0 ? headerRowHeight() : channelHeight(); }

    // --- Height zoom (S102, Patrik's decisions ZO1: a, ZO2: a, ZO3: a, ZO9: a) --
    //
    // The height of the rows in percent of the normal height, 50 to 300. The
    // header rows are always 60 % as high as a row (Patrik's verdict,
    // visual test S100 M17). A name that no longer fits into its row is
    // not drawn.
    static constexpr int kHeightMin = 50;
    static constexpr int kHeightMax = 300;
    static constexpr int kHeightStep = 10;  ///< per notch of the mouse wheel
    [[nodiscard]] int rowPercent() const { return m_rowPercent; }
    /// Set the height (limited to 50…300). The position of the content under
    /// `fixedY` stays put in the window (ZO5: the mouse cursor); -1 = the
    /// top edge below the ruler.
    void setRowPercent(int percent, int fixedY = -1);
    /// The height of a row and of a header row in pixels.
    [[nodiscard]] int channelHeight() const { return kRowHeight * m_rowPercent / 100; }
    [[nodiscard]] int headerRowHeight() const { return channelHeight() * m_headerShare / 100; }
    /// The height of a header row in percent of a row (default 60, the Composer). The
    /// Loop panel carries the tempo row there and needs it higher (SPT-5, TP1-3 a).
    static constexpr int kDefaultHeaderShare = 60;
    void setHeaderShare(int percent);
    [[nodiscard]] int headerShare() const { return m_headerShare; }

    // --- Resetting and panning (S102, Patrik's decisions ZO7: a, ZO8: a) --
    //
    // With the middle mouse button held, the visible section can be moved in both
    // directions. "Fit" resets the zoom.

    /// The whole length across the width, the rows at normal height.
    void resetZoom();
    /// Has the zoom been changed anywhere?
    [[nodiscard]] bool zoomChanged() const { return !showsWholeTime() || m_rowPercent != 100; }
    /// The gestures of the axis, one per line — for the tooltip of "Fit".
    [[nodiscard]] static QStringList zoomGestures();
    /// After Alt+wheel: prevents the release of Alt from switching the menu bar
    /// to the keyboard on Windows (also for the editors of the loop, E-Z1 a).
    static void detachAltFromMenu(const QWheelEvent& event);

    // --- Following the playhead (S102, Patrik's decision ZO6) ----------
    //
    // Zoomed in, the axis shows only a section; while playback is running,
    // the playhead moves out of it. With following on, the visible section follows it:
    // continuously (the marker stays in the middle) or page-wise (when the marker
    // leaves the section, it is at its left edge afterwards). As long as a
    // mouse button is pressed in the axis or on one of its scroll bars,
    // the section stands still.
    enum class FollowPlayhead
    {
        Off,
        Continuous,
        PageWise,
    };
    void setFollowPlayhead(FollowPlayhead kind) { m_followPlayhead = kind; }
    [[nodiscard]] FollowPlayhead followPlayhead() const { return m_followPlayhead; }
    /// A scroll bar is being dragged (or released): nothing follows for that long.
    void holdFollowPlayhead(bool hold) { m_scrollBarHeld = hold; }
    /// The rule of following for every scrolling view (S127, also the
    /// editors of the loop): the marker lies `inContent` pixels from the start of the
    /// content, visible are `width` pixels from `currentScroll` on. Returns where
    /// to scroll to (unclamped; `currentScroll` = stay).
    [[nodiscard]] static int scrollForMarker(FollowPlayhead kind, int inContent, int width, int currentScroll);

    /// The row under `y`: negative = a header row, from 0 on a row — also
    /// a number beyond the last one (the free area below it).
    /// `kNoRow` = the ruler; it stays put when scrolling and covers the
    /// rows that get under it.
    static constexpr int kNoRow = -1000;
    [[nodiscard]] int rowAt(int y) const;

    // --- Scrolling (S102, Patrik's decision ZO4: a) ------------------------------
    //
    // The axis manages its scrolling itself: the ruler stays at the top, the
    // rows scroll below it. The scroll bar is provided by the `AxisFrame`; without
    // it the mouse wheel scrolls all the same.

    /// The content is scrolled up by this many pixels (0 = at the very top).
    [[nodiscard]] int rollY() const { return m_rollY; }
    /// The largest value for `rollY`: this much content does not fit into the window.
    [[nodiscard]] int rollYMax() const;
    /// Scroll; the value is limited to 0…`rollYMax`.
    void setRollY(int y);
    /// Ruler, header rows and all rows, not scrolled.
    [[nodiscard]] int contentHeight() const;

    // --- Time zoom (S102, Patrik's decisions ZO1: a, ZO5: a, ZO9: a) -----------
    //
    // Without zoom the axis shows the whole length across its width ("whole") —
    // it cannot zoom out further. Zoomed in, the scale is fixed
    // (units per pixel), even if the content grows or the window
    // becomes wider; if everything then fits again, it is "whole" again.

    /// One step of the mouse wheel: factor 1.25.
    static constexpr double kZoomStep = 1.25;
    /// The scale that currently applies.
    [[nodiscard]] double unitsPerPixel() const;
    /// Does the axis show the whole length across its width?
    [[nodiscard]] bool showsWholeTime() const { return m_unitsPerPixel <= 0.0; }
    /// Zoom the time: `factor` above 1 = in. The time under `fixedX`
    /// stays at its position in the window (ZO5: the mouse cursor).
    void zoomTime(double factor, int fixedX);
    /// Back to the whole length.
    void showWholeTime();
    /// The time is scrolled left by this many pixels (0 = the start is at the left).
    [[nodiscard]] int rollX() const { return m_rollX; }
    [[nodiscard]] int rollXMax() const;
    void setRollX(int x);

Q_SIGNALS:
    /// `rollX`, `rollY` or their limits have changed (for the scroll bars).
    void scrollingChanged();
    /// The height of the rows is different (the panel remembers it).
    void rowPercentChanged(int percent);

protected:
    /// Does the axis show anything? Otherwise the mouse wheel does not zoom.
    [[nodiscard]] virtual bool isLoaded() const = 0;
    /// This many rows lie below the header rows (for `contentHeight`).
    [[nodiscard]] virtual int rowCount() const = 0;

    /// The length shown by the axis, in units. The derived axis sets it
    /// itself — and leaves it as it is during a drag: if the scale changed
    /// under the mouse, the clip would run away from it.
    [[nodiscard]] std::int64_t length() const { return m_length; }
    void setLength(std::int64_t length) { m_length = length; }
    /// Set the playhead without the visible section following and without redrawing.
    void setPositionSilently(std::int64_t position) { m_position = position; }
    /// Different content: the marker at the start, nothing scrolled, the whole
    /// length across the width. The height of the rows stays.
    void beginNew();
    /// After a change of content or size: bring the scrolling back within its
    /// limits and report `scrollingChanged`.
    void adjustScrolling();

    /// The width on which the time lies: without name column and margin.
    [[nodiscard]] int timeWidth() const;
    /// Does a line of text fit into this height? Otherwise the name is omitted.
    [[nodiscard]] bool nameFits(int high) const;
    /// Attach the submenu "Zoom" to `menu`.
    void fillZoomMenu(QMenu& menu);

    // --- Mouse: what the derived axis reports from its events --------
    /// Is any mouse button pressed in the axis? For that long the visible
    /// section does not follow (ZO6).
    void rememberButton(bool bottom) { m_buttonDown = bottom; }
    /// Panning with the middle mouse button: begin, follow the mouse, end.
    void beginPanning(QPoint place);
    [[nodiscard]] bool isPanning() const { return m_isPanning; }
    void panTo(QPoint place);
    void finishPanning();

    // --- Drawing -------------------------------------------------------------
    //
    // The ruler stays put when scrolling, the rows scroll below it; the
    // name column stays put when scrolling horizontally. Drawing therefore
    // uses clip regions: whatever is attached to a time, only to the right of the
    // name column (from its separator line on — the playhead is there at zero).
    struct Areas
    {
        QRect ruler;      ///< the ruler, whole width
        QRect rows;      ///< everything below the ruler, whole width
        QRect rulerTime;  ///< the ruler to the right of the name column
        QRect rowsTime;  ///< the rows to the right of the name column
    };
    [[nodiscard]] Areas areas() const;
    /// The ticks of the ruler with their labels, at distance `step` —
    /// only in the visible stretch of time. Each tick reaches down to `bottom`.
    void drawRulerTicks(QPainter& p, std::int64_t step, int bottom,
                              const std::function<QString(std::int64_t)>& label) const;

    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

private:
    /// The scale at which the whole length fits the width.
    [[nodiscard]] double unitsPerPixelWhole() const;
    /// Let the visible section follow the playhead when following requires it.
    void followMarker();

    int m_headerRows = 0;
    int m_headerShare = kDefaultHeaderShare;
    double m_finestPerPixel = 1.0;
    std::int64_t m_length = 0;
    std::int64_t m_position = 0;
    int m_rollY = 0;
    int m_rollX = 0;
    int m_rowPercent = 100;
    double m_unitsPerPixel = 0.0;  ///< the fixed scale; 0 = the whole length across the width
    int m_wheelRest = 0;  ///< what did not yet make a whole notch of the mouse wheel (height zoom)
    FollowPlayhead m_followPlayhead = FollowPlayhead::Off;
    bool m_buttonDown = false;      ///< any mouse button is pressed in the axis
    bool m_scrollBarHeld = false;  ///< a scroll bar is being dragged
    bool m_isPanning = false;        ///< the middle mouse button is pressed
    QPoint m_panStart;          ///< the mouse at the time of the press
    QPoint m_panScroll;           ///< `rollX` / `rollY` at the time of the press
};

/// An axis with its scroll bars (S102, Patrik's decision ZO4: a): the
/// vertical one is to the right of the axis and only appears if not all
/// rows fit into the window; the horizontal one is below it and only appears
/// if the time is zoomed in. Bars and axis keep each other
/// in sync.
class AxisFrame : public QWidget
{
    Q_OBJECT

public:
    explicit AxisFrame(Axis* axis, QWidget* parent = nullptr);
    [[nodiscard]] QScrollBar* verticalBar() const { return m_vertical; }
    [[nodiscard]] QScrollBar* horizontalBar() const { return m_horizontal; }

private:
    void syncScrollBars();

    Axis* m_axis = nullptr;
    QScrollBar* m_vertical = nullptr;
    QScrollBar* m_horizontal = nullptr;
};

}  // namespace lumi::ui
