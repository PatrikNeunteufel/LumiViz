/**
 * @file BarRuler.hpp
 * @brief Loop: the timeline of the Loop panel — ruler in bars, channels as
 *        rows, clips as blocks (docs/audio/Loop_Konzept.md §4c, stage 6a)
 *
 * Scale, zoom, scrolling, mouse wheel, panning and following the playhead come from the
 * base `lumi::ui::Axis` — the same operation as in the timeline of the
 * composer (decision Patrik S109, W1 b). The unit of the base is a
 * **tick** here, the 960th part of a bar: clips lie on whole bars, the
 * playhead runs in between.
 *
 * It is always editable (no Edit switch): a clip can be
 * moved — also into another channel — and lengthened and shortened at both edges in whole
 * patterns; the right click creates clips and channels.
 * Only the curves on the clip have a state of their own, the overlay (stage 28g).
 * The timeline does not change the loop itself: it reports the new version with
 * `edited`, the panel carries it out via undo and shows it back.
 */
#pragma once

#include "UI/widgets/Axis.hpp"
#include "loop/Exchange.hpp"
#include "loop/Editing.hpp"
#include "loop/ClipCurve.hpp"  // Stage 28g: the curves of the overlays
#include "loop/Freeze.hpp"
#include "loop/Loop.hpp"
#include "loop/TempoRow.hpp"  // TempoRange (SPT-5)
#include "loop/WaveEditor.hpp"  // WaveImage, decoder (stage 15e)

#include <QColor>
#include <QPoint>
#include <QRect>
#include <QString>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

class QPainter;

namespace lumi::loop
{

/// How a clip stands regarding Freeze, for the badge (stage 30g, FZ4 a A) — the panel computes it.
struct FreezeMarker
{
    FrozenState state = FrozenState::Off;
    bool isComputing = false;  ///< a job is freezing it right now: "computing… n %"
    double share = 0.0;   ///< the progress: 0 … 1
    // --- the hourglass (stage 30h; F4 a, FZ5 a to FZ7 a) ---
    bool showTime = false;  ///< above the threshold and not frozen
    double workMs = 0.0;   ///< the compute time, the work on one core (FZ6 a)
    int threads = 1;         ///< this many are computing — the waiting time is `workMs / threads`
    bool waiting = false;     ///< the hourglass shows the waiting time instead of the work (FZ7 a)
    bool estimated = false; ///< FZ9 a: not every sound measured yet — "~" before the number

    [[nodiscard]] double shownS() const { return (waiting ? workMs / std::max(1, threads) : workMs) / 1000.0; }
    [[nodiscard]] bool operator==(const FreezeMarker&) const = default;
};

class BarRuler : public lumi::ui::Axis
{
    Q_OBJECT

public:
    explicit BarRuler(QWidget* parent = nullptr);

    /// The number of ticks in a bar.
    static constexpr std::int64_t kTicksPerBar = 960;
    /// The column of channel names is wider here than in the base: on its right is
    /// the fader of the channel (stage 27e-2, decision Patrik LL12 a).
    static constexpr int kLoopHeaderWidth = 150;
    [[nodiscard]] int headerWidth() const override { return kLoopHeaderWidth; }
    /// The finest scale: four ticks per pixel, a bar is then 240 pixels wide.
    static constexpr double kFinestTicksPerPixel = 4.0;

    /// Show another loop (`loaded` false = the hint "no loop"):
    /// the selection is dropped, the zoom starts over.
    void setLoop(const Loop& loop, bool loaded);
    /// Show the edited version of the same loop (also after undo): zoom,
    /// scrolling and — where the clip still exists — the selection stay.
    void showEdited(const Loop& loop);
    [[nodiscard]] const Loop& loop() const { return m_loop; }

    /// The playhead: it is only drawn while the loop is playing.
    void setPlaying(bool isPlaying);
    /// Is the playhead shown (the panel is playing, or the composer is playing this loop)?
    [[nodiscard]] bool isPlaying() const { return m_playing; }
    /// The position in the pass, in steps (like `LoopPlayer::positionSteps`).
    void setPositionSteps(double steps);
    /// Further positions at which the composer plays this loop at the same time — the
    /// softer clips, drawn paler (S130, decision Patrik W8 a). Empty = none.
    void setSecondaryPositionSteps(std::vector<double> steps);
    [[nodiscard]] const std::vector<double>& secondaryPositionSteps() const { return m_secondarySteps; }
    /// Where Play starts (decision Patrik B4, S124), in steps; drawn in the
    /// ruler as long as the loop is not playing and it is not at the beginning.
    void setStartMarker(double steps);
    [[nodiscard]] double startMarker() const { return m_startSteps; }
    /// The position under `x`, in whole steps of the pass (for the ruler).
    [[nodiscard]] int stepAtX(int x) const;

    [[nodiscard]] int selectedChannel() const { return m_channel; }
    [[nodiscard]] int selectedClip() const { return m_clip; }
    /// The clicked clip, nullptr = none.
    [[nodiscard]] const LoopClip* selection() const;
    /// Mark exactly this clip (-1, -1 = none).
    void select(int channel, int clip);

    // --- Marking several clips (stage 12c) --------------------------------
    // Clips are marked with a click (one), Ctrl+click (add or remove) and a
    // frame on a free area. The one clicked last is the clip that
    // `selection` names — Edit base and Rename base apply to it.
    /// All marked clips; the clicked one is among them.
    [[nodiscard]] const std::vector<ClipPlace>& marked() const { return m_group; }
    [[nodiscard]] bool isMarked(int channel, int clip) const;
    /// Add the clip or take it out (Ctrl+click).
    void toggleMark(int channel, int clip);
    /// Mark exactly these clips; the first becomes the clicked one.
    void mark(const std::vector<ClipPlace>& places);
    void markAll();
    /// The clips the frame touches (in window points).
    [[nodiscard]] std::vector<ClipPlace> clipsIn(const QRect& frame) const;

    // --- Editing: what right click and keys trigger (also for tests) ---
    /// Place an empty clip (4 bars) at the bar — a drum kit or, with
    /// `PatternKind::Instrument`, an instrument. false = no room.
    bool newClip(int channel, int bar, PatternKind kind = PatternKind::Drumkit);
    /// *New wave clip...* (stage 15e, WV2 a): asks for an audio file (`FileChoice`), then,
    /// as for a sample layer, whether it goes to the user samples (S2 a), and creates the
    /// clip (`insertWaveClip`). false = cancelled or could not be copied.
    bool newWaveClip(int channel, int bar);
    /// Place a wave clip for `soundRef` at the bar (`newWaveClip` in Editing.hpp):
    /// the length from the file, without room a new channel. false = not possible.
    bool insertWaveClip(int channel, int bar, const QString& soundRef);
    /// What the timeline reads wave files with — for their length and the wave on the clip. Without
    /// it a wave clip shows no wave, and a new one is `kBarsNew` long.
    void setDecoder(Decoder decoder);
    /// The image of a wave file (remembered per file and status); empty = not readable.
    [[nodiscard]] const WaveImage& waveImage(const QString& soundRef) const;
    /// What the badge of a wave clip says: "~" (*Follow tempo* on), "♪" (Autotune has
    /// sections), both or empty.
    [[nodiscard]] static QString waveMarker(const Pattern& basis);
    /// The same, plus "source changed" after *Bounce* if the pattern it originates from is no longer
    /// the same in the loop (stage 15k-2, WV7 a).
    [[nodiscard]] static QString waveMarker(const Pattern& basis, const Loop& loop);
    /// Place a linked copy after the clicked clip — if several are
    /// marked, copies of all of them, as a group after them.
    bool duplicateSelection();
    /// Delete the clicked clip — or all marked ones.
    bool deleteSelection();
    /// Rename the base of the clicked clip (for all its copies).
    bool renameBase(const QString& name);
    /// "Edit base": request the editor of the base of the clicked clip
    /// (also the double click on a clip).
    bool editBase();
    /// "Make new base and edit" (decision Patrik S108, L8 a): detach the clicked
    /// clip from its base — it plays a copy under a new name —
    /// and request the editor of that copy.
    bool newBaseAndEdit();
    /// "Effects...": request the effects window for the marked clips
    /// (stage 12d). false = no clip marked.
    bool requestEffects();
    /// "Export audio..." (stage 30c, WX6 a): request the export of the clicked clip.
    /// false = none or several marked.
    bool requestExport();
    /// Request *Freeze clip* / *Unfreeze clip* (stage 30g, FZ4 a B) for the marked clips.
    /// false = none marked.
    bool requestFreeze(bool shouldFreeze);

    // --- Stage 33 (Loop_Konzept §4o, PE1, LC1 a): patterns, clips and tracks as files ---
    /// How the menus ask for a file: `saving` = save dialog; the path
    /// or empty (cancelled). Without a replacement `QFileDialog`; replaceable in tests.
    using FileChoice =
        std::function<QString(bool saving, const QString& title, const QString& suggestion, const QString& filter)>;
    static void setFileChoiceForTests(FileChoice choice);
    /// Ask for a file, by the same route (also the panel, *Load...*). Empty = cancelled.
    [[nodiscard]] static QString askForFilePath(QWidget* parent, bool saving, const QString& title, const QString& suggestion,
                                                const QString& filter);
    /// *Export pattern...* (the base of the clip), *Export clip...*, *Export track...*: asks
    /// for the file — suggested in the user folder — and writes it. false =
    /// cancelled or not written (then with a message).
    bool exportPatternToFile(int channel, int clip);
    bool exportClipToFile(int channel, int clip);
    bool exportChannelToFile(int channel);
    /// *Import pattern...* and *Import clip...* from `bar` in `channel`, *Import track...* as a
    /// new channel: asks for the file, inserts it (with undo) and reports what happened
    /// (converted, renamed, new channel, missing files). false = cancelled
    /// or no such file (then with a message).
    bool importData(ExchangeKind kind, int channel = -1, int bar = 0);

    /// The badges (FZ4 a A), per clip — channel, start bar —; a clip without an entry has none.
    void setFreezeMarkers(std::map<std::pair<int, int>, FreezeMarker> markers);
    [[nodiscard]] FreezeMarker freezeMarker(int channel, int startBar) const;
    /// What the badge says: "❄ frozen", "computing… 40 %", "❄ frozen · changed"; empty = none.
    [[nodiscard]] static QString freezeText(const FreezeMarker& marker);
    /// Its tooltip, with an explanation — for the hourglass both numbers (FZ7 a).
    [[nodiscard]] static QString freezeTooltip(const FreezeMarker& marker);
    /// What the hourglass says: "⏳ 3.2 s"; empty = none.
    [[nodiscard]] static QString timeText(const FreezeMarker& marker);
    void addChannel();
    void removeChannel(int channel);
    void renameChannel(int channel, const QString& name);
    void setChannelOn(int channel, bool on);
    /// Set the fader of the channel (stage 27e-2): clamped to `kChannelGainMinDb` …
    /// `kChannelGainMaxDb`, one undo step. Also dragging, wheel, double click and Ctrl+click on the field.
    void setChannelGain(int channel, double db);
    /// The field of the fader in the header of a channel; empty = the channel does not exist
    /// or its row is too low for text.
    [[nodiscard]] QRect faderField(int channel) const;
    /// The channel whose fader is being dragged (-1 = none).
    [[nodiscard]] int draggedFader() const { return m_faderDrag; }
    /// How the fader reads in the header: "+4.0 dB", "0.0 dB", "−6.5 dB", "−∞ dB".
    [[nodiscard]] static QString faderText(double db);
    /// What the status bar says over the fader.
    [[nodiscard]] static QString faderHint();
    /// Move the channel to another slot (S127, decision Patrik 7b a) —
    /// also by dragging the name or right click "Move channel up/down".
    /// Clips, marks and selection move along; one undo step.
    void shiftChannel(int from, int to);
    /// The channel that is being dragged by its name, and where it would land (-1 = none).
    [[nodiscard]] int draggedChannel() const { return m_channelDrag; }
    [[nodiscard]] int channelTarget() const { return m_channelTarget; }

    // --- Geometry (also for tests) ----------------------------------------
    [[nodiscard]] int xOfBar(int bar) const { return xOf(bar * kTicksPerBar); }
    /// The bar in which `x` lies (0 = the first).
    [[nodiscard]] int barAt(int x) const;
    /// The channel of the row under `y`; -1 = none (ruler, the row for a
    /// new channel, free area).
    [[nodiscard]] int channelAt(int y) const;
    /// The rectangle of a clip in the window; empty = it does not exist.
    [[nodiscard]] QRect clipRectangle(int channel, int clip) const;
    /// The number of bars the timeline shows for this loop: its length and a margin
    /// after it, so that things can be dragged beyond the end.
    [[nodiscard]] static int displayBars(const Loop& loop);
    /// The color of the clips of a base: each base has its own hue so that
    /// linked copies can be recognized (S109). `an` false = channel off, gray.
    [[nodiscard]] QColor baseColor(const QString& pattern, bool on) const;

    // --- Curves on the clip in overlays (stage 28e, 28g; Ü1 a, Ü2 a — replaces SK13 a) ---
    // Every clip with a curve draws it pale over its whole length; it is edited
    // only in an **overlay** (finding S280: the handle on the line was where one
    // grabs the clip to move it). A key without a modifier (Expression: E) or its
    // button in the header switches it on; the same key, the button or Esc switches it off again. In the
    // overlay all clips show their curve strongly with points, without a curve a
    // dashed line at the default ("Expression 1"); a click in a clip sets a
    // point and drags it (in sixteenths of a bar, freely with Alt), a point can be
    // dragged, a double click removes it, the menu has *Delete point* and *Clear …*. Clips
    // can then not be moved, changed in length or marked. Points after
    // the end of the clip are pale (SK8 a). A clip whose expression is 0 everywhere
    // carries "silent" next to its name.
    /// Switch the overlay on (id from `clipCurves()`) or off (empty).
    void setOverlay(const QString& id);
    /// The id of the overlay; empty = none.
    [[nodiscard]] const QString& overlay() const { return m_overlay; }
    /// The curve of the overlay; nullptr = none.
    [[nodiscard]] const ClipCurve* activeCurve() const;
    /// The button of curve `nr` (from `clipCurves()`) in the header; empty = no room.
    [[nodiscard]] QRect overlayButton(int nr) const;
    /// The height of a fraction 0 … 1 in the rectangle of a clip (1 top, 0 bottom).
    [[nodiscard]] static int yOfExpression(const QRect& clip, double value);
    /// The fraction under `y` in the rectangle of a clip, to hundredths.
    [[nodiscard]] static double expressionAt(const QRect& clip, int y);
    /// The position under `x` in bars from the start of the clip: to sixteenths of a
    /// bar, `free` to hundredths.
    [[nodiscard]] double clipPositionAt(const LoopClip& clip, int x, bool free) const;
    [[nodiscard]] int xOfClipPosition(const LoopClip& clip, double position) const;
    /// Does the mouse edit the curve of this clip — an overlay is on, the clip exists?
    [[nodiscard]] bool curveGrabbable(int channel, int clip) const;
    /// The point of the curve under the place (up to 5 pixels beside it); -1 = none.
    [[nodiscard]] int expressionPointAt(int channel, int clip, QPoint place) const;
    /// Does a click at the place set a point — the overlay is on, the place inside the clip?
    [[nodiscard]] bool onExpression(int channel, int clip, QPoint place) const;
    // The three changes apply to the curve of the overlay, without one to the expression.
    /// Set a point (at the same position it replaces the old one) — one undo step.
    bool setExpressionPoint(int channel, int clip, LanePoint point);
    bool deleteExpressionPoint(int channel, int clip, int index);
    /// *Clear expression*. false = the clip has no curve.
    bool clearExpression(int channel, int clip);

    // --- SPT-5 (Loop_Konzept §4q, SK-T1 a, TP1-3 a): the tempo row -----------------
    //
    // The header row below the ruler, above all channels, scrolls and zooms with the
    // timeline; as high as two channel rows (TP1-3 a assumes about 64 px). Up to the
    // first point the BPM field applies (dashed gray), points are connected by the ramps after
    // Friberg & Sundberg, a jump is a vertical line, dotted after the last
    // one. Operated like the lanes in the instrument editor (SV2 a); the curvature q
    // of a ramp is in the menu at the point where it starts. Every change is one undo step.
    /// The height of the tempo row in percent of a channel row.
    static constexpr int kTempoShare = 200;
    /// The tempo row to the right of the name column, in the window.
    [[nodiscard]] QRect tempoRectangle() const;
    /// The current value range of the row (TP1-3 a).
    [[nodiscard]] TempoRange currentTempoRange() const;
    [[nodiscard]] int yOfTempo(double bpm) const;
    /// The tempo under `y`, to whole BPM, within the value range.
    [[nodiscard]] double tempoAtY(int y) const;
    /// The position under `x` in steps of the arrangement: to steps, `free` to hundredths.
    [[nodiscard]] double tempoPositionAt(int x, bool free) const;
    [[nodiscard]] int xOfTempoPosition(double step) const;
    /// The point under the place (up to 5 pixels beside it); -1 = none.
    [[nodiscard]] int tempoPointAt(QPoint place) const;
    /// The line of a jump under the place (without the handles): the first of the two points; -1 = none.
    [[nodiscard]] int tempoLineAt(QPoint place) const;
    /// What the mouse can do at the place (the status bar); empty = not in the tempo row.
    [[nodiscard]] QString tempoGesture(QPoint place) const;
    /// Set a point (at the same position the old one takes the tempo) — one undo step.
    bool setTempoPoint(TempoPoint point);
    /// Turn the point `index` into a jump to `bpm`.
    bool setTempoJump(int index, double bpm);
    bool setTempoValue(int index, double bpm);
    /// The curvature of the ramp that starts at the point `index` (TP1-1 a: 1, 2, 3).
    bool setTempoShape(int index, int q);
    bool deleteTempoPoint(int index);
    /// *Clear tempo*. false = the lane is empty.
    bool clearTempo();

Q_SIGNALS:
    /// A clip was clicked — or the free area (then -1, -1).
    void selectionChanged();
    /// A change is finished: the new version and a word on it for undo.
    void edited(const lumi::loop::Loop& fresh, const QString& what);
    /// The editor of this base is to open.
    void editorRequested(const QString& pattern);
    /// *Record wave clip...* (stage 15k-1): record from this bar in this channel.
    void waveRecordingRequested(int channel, int bar);
    /// *Import MIDI tracks...* (stage 35d, MI1 a): tracks of a MIDI file from this bar.
    void midiRequested(int bar);
    /// *Export track as MIDI...* (stage 35f, ME1 a): this channel as a MIDI file.
    void midiExportRequested(int channel);
    /// The "Clip effects" window is to open for the marked clips.
    void effectsRequested();
    /// The "Export audio" window is to open for this clip (stage 30c).
    void exportRequested(int channel, int startBar);
    /// The marked clips are to freeze (`true`) or lose their badge (stage 30g).
    void freezeRequested(bool shouldFreeze);
    /// Stage 15k-2 (WV7 a): *Bounce to wave clip* (`again` false) or *Bounce again* for this clip.
    void bounceRequested(int channel, int startBar, bool again);
    /// *Revert to source* for this wave clip.
    void sourceRequested(int channel, int startBar);
    /// A click or drag in the ruler (B4): jump there, or start there.
    void positionSelected(int step);
    /// A hint on operation under the mouse (stage 27e-2: at the fader, also its
    /// value while dragging); empty = none any more.
    void hint(const QString& text);
    /// Stage 28g: the overlay is a different one (empty = none).
    void overlayChanged(const QString& id);

protected:
    bool event(QEvent* event) override;  ///< the tooltip of the Freeze badge
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    [[nodiscard]] bool isLoaded() const override { return m_loaded; }
    /// The channels and one row more: the area on which a new channel is created.
    [[nodiscard]] int rowCount() const override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    /// The channel whose fader `place` points at; -1 = none.
    [[nodiscard]] int faderAt(QPoint place) const;
    /// The mouse is over the fader of `channel` (-1 = over none): highlight and hint.
    void setFaderUnderMouse(int channel);
    /// A drag on a clip.
    enum class Handle
    {
        None,
        Move,
        EdgeLeft,
        EdgeRight,
        Frame,  ///< on a free area: a frame that marks clips
        Expression,  ///< Stage 28e: a point of the expression on the clicked clip
        Tempo,         ///< SPT-5: a point of the tempo lane, in position and value
        TempoHandle,    ///< SPT-5: a handle of a jump, vertical only
        TempoLine,   ///< SPT-5: the line of a jump, both points horizontally
    };
    /// SPT-5: a press in the tempo row — grab a point, place a jump
    /// (Shift) or set a new point with the tempo of the line (Alt: free).
    void pressTempo(QPoint place, Qt::KeyboardModifiers keys);
    /// SPT-5: drag the grabbed point (or jump) to the place — between its neighbors.
    void dragTempo(QPoint place, bool free);
    /// SPT-5: draw the tempo row (from `paintEvent`).
    void drawTempo(QPainter& p);
    /// SPT-5: double click on a point — the field for its tempo.
    void askTempoValue(int index);
    /// SPT-5: the menu in the tempo row; false = the place is not in it.
    bool tempoMenu(const QContextMenuEvent& event);
    /// SPT-5: sanitize a changed lane and report it as an undo step; false = nothing changed.
    bool reportTempo(Loop fresh, const QString& what);
    int m_tempoIndex = -1;        ///< the grabbed point of the tempo lane
    bool m_tempoNew = false;      ///< the drag started with a new point
    bool m_tempoJumpNew = false;  ///< the drag started with Shift+click (a new jump)
    bool m_hintTempo = false;  ///< the hint is currently about the tempo row
    /// The curve the changes apply to: that of the overlay, without one the expression.
    [[nodiscard]] const ClipCurve& curveToEdit() const;
    /// Place a point in the curve without reporting it; its slot, -1 = not possible.
    int placeExpressionPoint(LoopClip& clip, LanePoint point) const;
    /// Stage 28g: the menu in the overlay; false = the place hits no clip.
    bool overlayMenu(const QContextMenuEvent& event);
    QString m_overlay;  ///< Stage 28g: the id of the overlay, empty = none
    /// Drag the grabbed point to this position: between its neighbors, inside the clip.
    void dragExpression(QPoint place, bool free);
    /// Draw the curve of a clip (from `paintEvent`).
    void drawExpression(QPainter& p, int channel, int clip, const QRect& r);
    /// Stage 15e: draw the wave of a wave clip, per repeat (from `paintEvent`).
    void drawWave(QPainter& p, const Pattern& basis, const LoopClip& clip, const QRect& r);
    Decoder m_decoder;                        ///< Stage 15e: what wave files are shown with
    mutable std::map<QString, WaveImage> m_images;  ///< the image per file and status
    int m_expressionIndex = -1;    ///< the grabbed point
    bool m_expressionNew = false;  ///< the drag started with a new point
    bool m_hintExpression = false;  ///< the hint is currently about the curve
    /// Bring the marks into order after the loop or the
    /// clicked clip has changed: what no longer exists is dropped;
    /// the clicked one is always among them.
    void sanitizeGroup();
    [[nodiscard]] ClipPlace placeOf(int channel, int clip) const;
    [[nodiscard]] Handle gripAt(QPoint place, int* channel, int* clip) const;
    void dragTo(QPoint place);
    void abortDrag();
    /// Show a self-created version, set the selection and report it.
    void apply(const Loop& fresh, int channel, int clip, const QString& what);

    Loop m_loop;
    bool m_loaded = false;
    bool m_playing = false;
    int m_channel = -1;
    int m_clip = -1;

    Handle m_handle = Handle::None;
    bool m_dragRunning = false;  ///< the mouse has moved far enough since the press
    QPoint m_dragStart;
    std::int64_t m_dragOffset = 0;  ///< distance mouse – clip start at the press, in ticks
    int m_dragChannel = -1;            ///< Channel and
    int m_dragClip = -1;             ///< slot of the clip in `m_beforeDrag`
    Loop m_beforeDrag;                  ///< the state at the press

    std::vector<ClipPlace> m_group;     ///< all marked clips
    std::map<std::pair<int, int>, FreezeMarker> m_freeze;  ///< the Freeze badges (stage 30g)
    std::vector<ClipPlace> m_groupBefore;  ///< the marks at the press
    /// The press hit one of several marked clips: if there is no drag,
    /// only this one stays marked on release.
    bool m_clickCollects = false;
    int m_goodChannel = 0;  ///< the last offset of the group at which there was room
    int m_goodBar = 0;
    QRect m_frame;      ///< the frame while it is being drawn
    double m_startSteps = 0.0;  ///< B4: where Play starts
    std::vector<double> m_secondarySteps;  ///< W8 a: the paler markers of the softer clips
    bool m_inRuler = false;       ///< the mouse is dragging in the ruler
    int m_channelDrag = -1;           ///< the channel that is being dragged by its name (7b)
    int m_channelTarget = -1;          ///< the slot it would drop into
    QPoint m_channelDragStart;
    int m_faderDrag = -1;         ///< the channel whose fader is being dragged (27e-2)
    int m_faderStartY = 0;
    double m_faderStartDb = 0.0;
    int m_faderUnderMouse = -1;   ///< highlighted while the mouse is over it
    int m_faderWheelRest = 0;      ///< a fine wheel accumulates until it reaches a notch
};

}  // namespace lumi::loop
