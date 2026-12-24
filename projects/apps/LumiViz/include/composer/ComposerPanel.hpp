/**
 * @file ComposerPanel.hpp
 * @brief Composer: the panel for viewing (docs/ui/Composer_Konzept.md §7, stage C2b)
 *
 * **Header:** switch Composer on, Play / Pause, Stop, Loop, Resume after
 * restart, the position as a time, the name of the file. **Timeline:** ruler with
 * playhead (click and drag jump), the channels as rows, the clips as blocks
 * with their level curve. **Clip row:** file, start, end and blend mode of the
 * clicked clip.
 *
 * Nothing is edited here yet (C3). The panel only operates the
 * `composer/Sitzung` of the window — the same one that menu and startup go through.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`; the
 * registration in `PanelAutoReg.cpp` is seam N8.
 */
#pragma once

#include "UI/panels/PanelBase.hpp"
#include "UI/widgets/Axis.hpp"
#include "composer/Editing.hpp"
#include "composer/Composition.hpp"

#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

class QCheckBox;
class QMenu;
class QMimeData;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QScrollBar;
class VisualizerWidget;

namespace lumi::composer
{

class Session;

/// The timeline: ruler, playhead, channels and clips. Shows the whole length of
/// the composition across its width — or, zoomed in in time, an excerpt (S102,
/// concept §7). It scrolls itself: the ruler stays at the top, the column of
/// channel names on the left.
///
/// Scale, zoom, scrolling, mouse wheel, panning and following the playhead have
/// come from the base `lumi::ui::Axis` since S109 (the loop panel gets the same
/// operation); the unit of the base is the millisecond here. The names with "Ms"
/// and "master" below are those of the base, named for this axis.
class Timeline : public lumi::ui::Axis
{
    Q_OBJECT

public:
    explicit Timeline(QWidget* parent = nullptr);

    /// What is shown; `loaded` false = the hint "no composition".
    void setComposition(const Composition& composition, bool loaded);
    /// The position at which the playhead is currently drawn.
    [[nodiscard]] std::int64_t positionMs() const { return position(); }
    /// Overlap in the loop (S99, decision Patrik: show both windows). `loop`: loop
    /// is on — then the first and the last seconds of the composition are tinted,
    /// as far as their overlap reaches. `secondMs`: the position in the rear window
    /// that is currently running along — a second, paler marker; -1 = none.
    void setLoop(bool loop, std::int64_t secondMs);
    [[nodiscard]] bool loop() const { return m_loop; }
    [[nodiscard]] std::int64_t secondPositionMs() const { return m_secondMs; }
    /// The Composer is off: the clips paler, the marker dashed.
    void setOn(bool on);
    /// Editing (C3a, switch Edit): clips can be moved, dragged at the edges and
    /// deleted with Del. Off = view and click only.
    void setEditing(bool on);
    [[nodiscard]] bool edit() const { return m_edit; }
    /// Show the edited version of the same composition (also after undo); position
    /// and — where the clip still exists — selection stay.
    void showEdited(const Composition& composition);
    /// Snap a time while dragging: to edges of other clips and the playhead,
    /// otherwise to the grid of the file. `except` = the dragged clip (channel,
    /// clip) in `in`.
    [[nodiscard]] std::int64_t snap(std::int64_t timeMs, const Composition& in, int exceptChannel,
                                     int exceptClip) const;

    // --- Bringing in new things (C3b) — all only while editing ---------------
    /// Drop preset files at the position `place`: into the row below it as new
    /// clips one after another; below the last row a new channel is created.
    /// `keys` as when dragging (Ctrl shortens, Ctrl+Shift pushes, Alt free).
    /// false = nothing inserted.
    bool dropFiles(QPoint place, const QStringList& files,
                     Qt::KeyboardModifiers keys = Qt::NoModifier);
    /// Append an empty channel.
    void addChannel();

    // --- Audio channel (C5) — songs as clips ---------------------------------
    //
    // Songs drop only into audio channels, presets only into visual channels;
    // below the last row a channel of the first file's kind is created. The
    // timeline knows no audio engine: the panel passes in extensions, song
    // lengths and envelopes.

    /// Append an empty audio channel (called A1, A2 ...).
    void addAudioChannel();
    /// Which extensions count as a song (lower case, without the dot).
    void setAudioExtensions(const QStringList& extensions) { m_audioExtensions = extensions; }
    /// Where the length of a song comes from; without info a new audio clip is 20 s long.
    void setSongLength(SongLength lengthOf) { m_songLength = std::move(lengthOf); }
    /// The envelope of a song (one value 0…1 per `msPerValue` milliseconds) —
    /// the waveform in the audio clip. Empty = not readable; that is remembered too.
    void setEnvelope(const QString& file, std::vector<float> envelope, int msPerValue);
    [[nodiscard]] bool hasEnvelope(const QString& file) const { return m_envelopes.contains(file); }
    /// The files in a drag that qualify as clips: presets and songs.
    [[nodiscard]] QStringList dropFileList(const QMimeData* data) const;
    /// Where the files of a drag would land at `place` — channel, start and end
    /// per file. From this the axis draws the shadow of the clips while dragging in
    /// (request Patrik S98). Empty = nothing drops there (ruler, row of the other
    /// kind, not editing). A channel equal to the number of channels means: below
    /// the last row a new one would be created.
    struct Shadow
    {
        int channel = -1;
        std::int64_t startMs = 0;
        std::int64_t endMs = 0;
    };
    [[nodiscard]] std::vector<Shadow> dropShadows(QPoint place, const QStringList& files,
                                                     Qt::KeyboardModifiers keys = Qt::NoModifier) const;

    // --- Insert marker, copy / cut / paste (S98) -----------------------------
    //
    // Decision Patrik S98 (a): a click on a free position of a channel row sets
    // the insert marker there — channel and position. "Paste" places the clip from
    // the store with its START at the marker; the playhead stays where it is. The
    // store applies to all timelines of the program and carries a clip with its
    // curve, blend mode and onset.

    /// Channel of the insert marker, -1 = there is none.
    [[nodiscard]] int markerChannel() const { return m_markerChannel; }
    [[nodiscard]] std::int64_t markerMs() const { return m_markerMs; }
    /// Set the marker (`channel` -1 = remove it). Only while editing.
    void setMarker(int channel, std::int64_t positionMs);
    /// Put the clicked clip into the store. false = none clicked.
    bool copy();
    /// Copy and remove the clip (only while editing).
    bool cutOut();
    /// Place the clip from the store at the insert marker — only into a channel of
    /// its kind; if there is already a clip there, into the next gap it fits into.
    /// Afterwards the marker is behind it. Without a marker: after the clicked
    /// clip, in its channel. false = nothing inserted.
    bool paste();
    /// Is there a clip in the store — and is it a song (`tone`)?
    [[nodiscard]] static bool isStoreFull(bool* tone = nullptr);
    static void clearStore();

    void removeChannel(int channel);
    void renameChannel(int channel, const QString& name);
    void setChannelOn(int channel, bool on);
    /// Move the channel to another place in the list (S100, decision Patrik V1 a):
    /// the order is the mixing order of the image channels, the top CH is at the
    /// bottom in the image. Selection and insert marker follow their channel. Also
    /// by dragging the channel name in the left column.
    void shiftChannel(int from, int to);
    /// Arrange the channels by kind (S100, decision Patrik S1 a): images first or
    /// audio first; within a kind the order stays, the image does not change.
    /// Selection and insert marker follow their channel.
    void sortChannels(bool visualFirst);
    /// Set the color of the channel (0xRRGGBB; S100, decision Patrik K1 b). Below
    /// zero: back to the series of its kind — the first color that no other channel
    /// of that kind carries. Only while editing, through undo.
    void colorChannel(int channel, std::int32_t color);
    /// The channel of the row under `y`, -1 = no row (ruler, free area).
    [[nodiscard]] int channelAt(int y) const;

    // --- Fade-in and fade-out (C4) — only while editing ----------------------
    /// Center of the fade handle at the top of the clip: at the end of the fade-in
    /// (`fadeIn`) or at the start of the fade-out. (-1,-1) = the clip has no handles
    /// (it does not exist, or its curve is not a simple fade).
    [[nodiscard]] QPoint fadeHandle(int channel, int clip, bool fadeIn) const;
    /// Center of one of the two Bézier handles (`nr` 0 or 1) of a fade.
    [[nodiscard]] QPoint bezierHandle(int channel, int clip, bool fadeIn, int nr) const;
    /// Set the shape of a fade (right-click). A fade of length zero becomes two
    /// seconds long — otherwise the choice would not be visible.
    void setFadeShape(int channel, int clip, bool fadeIn, CurveShape shape);

    /// Set the shape of a fade from a fade preset (right-click); duration and the
    /// other side stay. A fade of length zero becomes two seconds long. A name that
    /// does not exist changes nothing.
    void setFadePreset(int channel, int clip, bool fadeIn, const QString& name);
    /// Set the shape of a segment from a segment preset; placement, extent and
    /// "Flipped" stay.
    void setSegmentPreset(int channel, int clip, int piece, const QString& name);

    // --- Parts of the level curve (C4 part 2) --------------------------------
    /// Open the curve of a part: the clip gets clicked, `openCurveRequested` is
    /// emitted. A fade without duration gets two seconds while editing.
    void openCurve(int channel, int clip, Part part);
    /// Place a segment with its center at `timeInClipMs` into the clip and open
    /// its curve (only while editing).
    void addSegment(int channel, int clip, std::int64_t timeInClipMs);
    void removeSegment(int channel, int clip, int piece);
    /// Set the gain of an audio clip to 0 dB (right-click "Reset gain", S126, G2).
    void resetGain(int channel, int clip);
    /// Toggle a clip on or off (right-click "Clip enabled", Ctrl+E; S126, D1 c).
    /// Only while editing, like "Channel enabled".
    void toggleClip(int channel, int clip, bool on);
    /// The part the Curve Editor is attached to — marked on the clicked clip.
    void setPart(Part part);
    /// Center of a handle of the segment at the top of the clip: `which` 0 = the
    /// diamond in the center (move), -1 / +1 = the line at the left / right edge
    /// (extent). (-1,-1) = none — the segment does not exist, or it is too narrow
    /// for edge handles.
    [[nodiscard]] QPoint segmentHandle(int channel, int clip, int piece, int which) const;

    /// The version the axis is currently showing.
    [[nodiscard]] const Composition& composition() const { return m_composition; }
    [[nodiscard]] int selectedChannel() const { return m_channel; }
    [[nodiscard]] int selectedClip() const { return m_clip; }
    /// The clicked clip, nullptr = none.
    [[nodiscard]] const VisualClip* selection() const;

    // --- Geometry (also for tests) ------------------------------------------
    //
    // `xOf`, `positionOf`, `yOfRow`, `rowTop`, `rowHeight`, `rowAt`,
    // zoom and scrolling: see `lumi::ui::Axis`.

    /// Channel of a row: the order of the file, the first channel at the top
    /// (decision Patrik S95) — in the image it is at the bottom, later ones above it.
    [[nodiscard]] int channelOfRow(int row) const;

    /// The row of the first channel starts here: below the ruler is the row of the
    /// level curve of the whole composition (S100).
    /// The MASTER row is lower than a channel: 60 % (Patrik's verdict, Sichttest
    /// S100 M17 — also applies to future master rows).
    static constexpr int kMasterHeight = kRowHeight * 60 / 100;
    /// Four master rows (S101, decisions Patrik AM1: a, KS1: a): MASTER,
    /// VISUAL, AUDIO, KARAOKE — the header rows of the base, as rows -4
    /// (MASTER) to -1 (KARAOKE), see `rowOf`.
    static constexpr int kMasterRows = 4;
    static constexpr int kChannelsTop = kRulerHeight + kMasterRows * kMasterHeight;

    // --- Height zoom (S102, decisions Patrik ZO1: a, ZO2: a, ZO3: a, ZO9: a) ---
    //
    // The height of the rows in percent of the normal height, 50 to 300 — also
    // smaller than before, to see more channels (addition by Patrik). The master
    // rows are always 60 % as high as a channel. A name that no longer fits into
    // its row is not drawn (the tooltip names it). If the channels are lower than
    // 24 pixels (below 70 %), the points of the level curve cannot be dragged — in
    // any row; moving and dragging at the edges still work. The app (the panel)
    // remembers the height.

    /// The height of a master row in pixels.
    [[nodiscard]] int masterHeight() const { return headerRowHeight(); }
    /// Can the points of the level curve (fades, handles, segments) be dragged?
    [[nodiscard]] bool curvePointsDraggable() const { return channelHeight() >= 24; }

    // --- Time zoom (S102, decisions Patrik ZO1: a, ZO5: a, ZO9: a) ------------
    //
    // The time zoom is not remembered: a loaded composition starts out whole.

    /// The finest scale: one millisecond per pixel (my own choice).
    static constexpr double kFinestMsPerPixel = 1.0;
    /// The scale currently in effect.
    [[nodiscard]] double msPerPixel() const { return unitsPerPixel(); }

    // --- the level curve of the whole composition (S100, decision Patrik F7 c) --
    //
    // It lies as ONE clip across the whole length in a row of its own below the
    // ruler ("MASTER") and can be clicked like a clip: handles, right-click and
    // Curve Editor go the same ways. Its "channel" is `kMaster`, its clip 0 —
    // everywhere the axis takes channel and clip (`fadeHandle`, `segmentHandle`,
    // `openCurve`, `addSegment` …). Moving, edges, copying and deleting do not
    // exist for it.
    //
    // S101 (decision Patrik AM1: a): below it two more such rows, VISUAL (only the
    // image) and AUDIO (only the audio) — the same ways, "channels" of their own.
    // The fixed end is dragged only on the MASTER row.
    static constexpr int kMaster = -2;
    static constexpr int kMasterVisual = -3;
    static constexpr int kMasterAudio = -4;
    /// KARAOKE (decision Patrik KS1: a): how strongly the karaoke layer is applied.
    static constexpr int kMasterKaraoke = -5;
    [[nodiscard]] static constexpr bool isMaster(int channel)
    {
        return channel <= kMaster && channel >= kMasterKaraoke;
    }
    [[nodiscard]] static constexpr MasterKind masterKind(int channel)
    {
        return channel == kMasterVisual      ? MasterKind::Image
               : channel == kMasterAudio     ? MasterKind::Audio
               : channel == kMasterKaraoke ? MasterKind::Karaoke
                                         : MasterKind::Total;
    }
    /// The row of a channel: CH1 in 0; MASTER in -4, VISUAL in -3, AUDIO
    /// in -2, KARAOKE in -1 (below the ruler).
    [[nodiscard]] static constexpr int rowOf(int channel)
    {
        return isMaster(channel) ? kMaster - channel - kMasterRows : channel;
    }
    /// The "channel" of a master row (negative).
    [[nodiscard]] static constexpr int masterOfRow(int row)
    {
        return kMaster - (row + kMasterRows);
    }
    /// Is one of the three master rows clicked — and which one?
    [[nodiscard]] bool isTotalSelected() const { return isMaster(m_channel); }
    [[nodiscard]] MasterKind selectedMasterKind() const { return masterKind(m_channel); }
    /// Click the curve of the composition (like a click into its row).
    void selectTotal();

Q_SIGNALS:
    /// Click or drag in the ruler.
    void jump(qint64 positionMs);
    /// A clip was clicked — or the free area (then -1, -1).
    void selectionChanged();
    /// A drag was released or a clip deleted: the new version and a few words
    /// about it for undo ("Move clip").
    void edited(const lumi::composer::Composition& fresh, const QString& what);
    /// These files have just been inserted as clips.
    void filesDraggedIn(const QStringList& files);
    /// The curve of this part of the clicked clip is to go into the Curve Editor.
    void openCurveRequested(lumi::composer::Part part);
    /// Right-click "Match loudness to this clip..." (S127, G5-4 a).
    void matchLoudness(int channel, int clip);
    /// Right-click "Open in Loop panel" on a loop clip (S130, request Patrik) —
    /// even without Edit; the Loop panel asks about unsaved changes.
    void openLoopInPanel(const QString& file);
    /// Right-click "Export audio..." on a loop clip (stage 30c) — even without Edit.
    void exportLoop(int channel, int clip);

protected:
    [[nodiscard]] bool isLoaded() const override { return m_loaded; }
    /// The channels — while editing one row more (the area on which a new channel
    /// is created), at least two.
    [[nodiscard]] int rowCount() const override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;

public:
    /// The axis shows this much time for this composition: its length and some
    /// room behind it, so that things can be dragged beyond the end.
    [[nodiscard]] static std::int64_t displayLength(const Composition& composition);

private:
    void deleteSelection();
    /// Show a version created by the axis itself and set the selection.
    void apply(const Composition& fresh, int channel, int clip);
    /// The name that would be at `place` but is not drawn (for the tooltip); empty = none.
    [[nodiscard]] QString hiddenName(QPoint place) const;
    [[nodiscard]] QRect clipRectangle(int row, const VisualClip& clip) const;
    /// The clip at (channel, clip) in `in`, nullptr = does not exist. For
    /// `kMaster` the curve of the composition as a clip — it is placed into
    /// `store` for this.
    [[nodiscard]] static const Clip* clipIn(const Composition& in, int channel, int clip, Clip& store);
    /// Write the (edited) clip back to its place in `in`.
    static void writeClip(Composition& in, int channel, int clip, const Clip& fresh);
    mutable Clip m_total;  ///< the curve of the composition as a clip, for `selection`

    Composition m_composition;
    bool m_loaded = false;
    bool m_on = false;
    bool m_loop = false;        ///< loop is on: show the windows of the overlap
    std::int64_t m_secondMs = -1;    ///< the position in the rear window, -1 = none
    int m_channel = -1;
    int m_clip = -1;
    bool m_isDragging = false;  ///< mouse pressed in the ruler
    bool m_edit = false;

    /// A drag on a clip (only while editing).
    enum class Handle
    {
        None,
        Move,
        EdgeLeft,
        EdgeRight,
        FadeIn,   ///< length of the fade-in
        FadeOut,
        BezierIn1,  ///< the two handles of the fade-in
        BezierIn2,
        BezierOut1,
        BezierOut2,
        SegmentPlacement,   ///< move a segment
        SegmentLeft,  ///< its extent, dragged at the left
        SegmentRight, ///< or right edge
    };
    /// The time range of a fade of the clip in pixels; false = none.
    [[nodiscard]] bool fadeRange(int channel, int clip, bool fadeIn, QRect* clipRect, int* x0,
                                      int* x1, Fades* fades) const;
    [[nodiscard]] Handle gripAt(QPoint place, int* channel, int* clip, int* piece = nullptr) const;
    void dragTo(QPoint place, Qt::KeyboardModifiers keys);
    void abortDrag();

    Handle m_handle = Handle::None;
    bool m_dragRunning = false;        ///< the mouse has moved far enough since the press
    QPoint m_dragStart;
    std::int64_t m_dragOffsetMs = 0; ///< distance mouse – clip start at the press
    int m_dragChannel = -1;             ///< channel and
    int m_dragClip = -1;              ///< slot of the clip in `m_beforeDrag`
    int m_dragSegment = -1;            ///< the dragged segment (handles of the segments)
    Composition m_beforeDrag;            ///< the state at the press
    QPoint m_dropPlace{-1, -1};        ///< where a drag from outside is currently pointing (-1 = none)
    bool m_dropAudio = false;          ///< the drag carries only songs
    QStringList m_dropFiles;       ///< what the drag carries
    Qt::KeyboardModifiers m_dropModifiers = Qt::NoModifier;
    int m_channelDrag = -1;             ///< the channel being dragged by its name (-1 = none)
    int m_channelTarget = -1;            ///< the place it would drop into
    QPoint m_channelDragStart;
    int m_markerChannel = -1;           ///< the insert marker: channel (-1 = none)
    std::int64_t m_markerMs = 0;      ///< and position

    /// Place the files at `place` into `fresh` — for the drop and, on a copy, for
    /// the shadow. false = nothing drops there.
    bool placeFiles(Composition& fresh, QPoint place, const QStringList& files,
                     Qt::KeyboardModifiers keys, int* channel, int* slot, QStringList* fitting,
                     std::vector<Shadow>* placed) const;
    [[nodiscard]] std::int64_t songLength(const QString& file) const;
    mutable QHash<QString, std::int64_t> m_songLengths;  ///< already queried (the shadow asks on every movement)
    Part m_part;                     ///< the part in the Curve Editor (marked)

    /// The envelope of a song as the audio engine delivers it.
    struct Envelope
    {
        std::vector<float> values;
        int msPerValue = 0;
    };
    QStringList m_audioExtensions;
    SongLength m_songLength;
    QHash<QString, Envelope> m_envelopes;
};

/// The timeline with its scroll bars (S102, decision Patrik ZO4: a) — the
/// `lumi::ui::AxisFrame` with the object names of the Composer.
class TimelineFrame : public lumi::ui::AxisFrame
{
    Q_OBJECT

public:
    explicit TimelineFrame(Timeline* axis, QWidget* parent = nullptr);
};

class CurveWindow;
class LoudnessDialog;

class ComposerPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit ComposerPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~ComposerPanel() override;

    /// The timeline scrolls itself (many channels).
    [[nodiscard]] bool scrollsItself() const override { return true; }
    [[nodiscard]] int preferredArea() const override { return Qt::BottomDockWidgetArea; }
    /// Wide and flat — not the tall format of the other panels.
    [[nodiscard]] QSize sizeHint() const override { return {900, 300}; }

    /// The window whose composition the panel shows. Without this call the panel
    /// looks for it itself when shown.
    void setVisualizerWindow(VisualizerWidget* window);
    [[nodiscard]] Session* session() const;
    [[nodiscard]] Timeline* timeline() const { return m_timeline; }
    /// The Curve Editor window; nullptr as long as no curve has been opened yet.
    [[nodiscard]] CurveWindow* curveWindow() const;
    /// The Edit switch — set like a click on the check box (S105, for the
    /// action `edit` of the Sichttest control).
    void setEditing(bool on);
    [[nodiscard]] bool edit() const;

    /// A position as text: minutes, seconds, tenths ("1:23.4").
    [[nodiscard]] static QString timeText(std::int64_t ms);
    /// The gain of an audio clip as text, with sign ("+12.0 dB", S126).
    [[nodiscard]] static QString gainText(double db);
    /// The Gain field of the footer row (S126, G2) — for tests.
    [[nodiscard]] QDoubleSpinBox* gainField() const { return m_gain; }
    /// Open the Match loudness dialog (S127, G5) — or bring the open one to the
    /// front. `asTarget`: the clip is the target (right-click), otherwise only its
    /// row is marked (button next to Gain). Only with Edit; while it is open, Edit
    /// is grayed out (G5-2 a). nullptr = not possible.
    LoudnessDialog* openMatching(int channel, int clip, bool asTarget);
    /// Right-click "Export audio..." on a loop clip (stage 30c; WX3 a, WX6 a), even
    /// without Edit: the *Export audio* window for the loop over offset and length of the
    /// clip, modal through `lumi::ui::executeDialog`. false = no loop clip there.
    bool openLoopExport(int channel, int clip);
    /// The open Match loudness dialog, nullptr = none.
    [[nodiscard]] LoudnessDialog* matchingDialog() const;
    /// Does the chain file contain a Host Switcher? Then two switchers are at work in
    /// the Composer — the panel warns about that when adding it (decision S88).
    [[nodiscard]] static bool hasHostSwitcher(const QString& filePath);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void setupUI();
    void findWindow();
    /// Everything new: a different composition (or none).
    void showComposition();
    /// Switches, buttons, position — on every change and on the timer tick.
    void showStatus();
    /// File name with asterisk and the Save / Save As buttons.
    void showFile();
    void showClip();
    /// The "Fixed end" switch and its time.
    void showEnd();
    /// The Match loudness... button: there with a composition, enabled with Edit and an audio clip.
    void showMatchingButton();
    /// Execute a change — through the app's CommandBus (undo / redo), directly
    /// if there is none.
    void applyEdit(const Composition& fresh, const QString& what);
    /// Show the Curve Editor (it is created the first time) and attach it to `part`.
    void openCurve(Part part);
    /// Give the Curve Editor the state of the clicked clip.
    void showCurve();
    /// For every song of the composition whose waveform is still missing, fetch the
    /// envelope — one after another, in a thread of its own (the engine decodes the
    /// whole file for it).
    void loadEnvelopes();
    void startEnvelope();

    QStringList m_envelopesPending;                         ///< songs whose envelope is still pending
    QString m_envelopeRunning;                             ///< the one the thread is working on
    std::thread m_envelopeThread;
    std::shared_ptr<std::atomic<bool>> m_envelopeCancel;

    QPointer<VisualizerWidget> m_window;
    QPointer<Session> m_session;
    QPointer<CurveWindow> m_curves;
    Part m_curvesPart;

    QCheckBox* m_on = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_stop = nullptr;
    QPushButton* m_loop = nullptr;
    QPushButton* m_resume = nullptr;
    QLabel* m_time = nullptr;
    QLabel* m_fileIcon = nullptr;  ///< the file icon of the composition before the name (S100)
    QLabel* m_file = nullptr;
    Timeline* m_timeline = nullptr;
    QLabel* m_clipRow = nullptr;
    QCheckBox* m_edit = nullptr;
    QCheckBox* m_sync = nullptr;
    QCheckBox* m_karaoke = nullptr;  ///< coupled with "Karaoke on" of the Karaoke panel (S101)
    QCheckBox* m_followPlayhead = nullptr;  ///< Scroll with playhead (S102, decision Patrik ZO6)
    QPushButton* m_new = nullptr;
    QPushButton* m_load = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_saveAs = nullptr;
    QLabel* m_mixTitle = nullptr;
    QComboBox* m_mixMode = nullptr;
    QLabel* m_gainTitle = nullptr;
    QDoubleSpinBox* m_gain = nullptr;  ///< gain of the clicked audio clip, instead of Blend (S126, G2)
    QPushButton* m_matchingButton = nullptr;   ///< Match loudness... next to Gain (S127, G5-4 a)
    QPointer<LoudnessDialog> m_matching;     ///< the open Match loudness dialog
    QCheckBox* m_endFixed = nullptr;
    QDoubleSpinBox* m_endTime = nullptr;
    QDoubleSpinBox* m_overlap = nullptr;  ///< Loop overlap (S99)
    QCheckBox* m_songsOverlap = nullptr;       ///< Songs overlap themselves (S99)
    QCheckBox* m_visualsOverlap = nullptr;      ///< Visuals overlap themselves (S99)
    QCheckBox* m_limiter = nullptr;            ///< Limiter am Mixer (G4b a, S127)
    QDoubleSpinBox* m_fadeIn = nullptr;    ///< Fade in of the whole composition (S99)
    QDoubleSpinBox* m_fadeOut = nullptr;     ///< Fade out of the whole composition (S99)
    int m_shown = -1;  ///< what switches and buttons showed last
    /// what the Resume button showed last (−1: nothing yet) — not `isChecked`,
    /// the click already toggles that beforehand (Sichttest 11, S130)
    int m_resumeShown = -1;
};

}  // namespace lumi::composer
