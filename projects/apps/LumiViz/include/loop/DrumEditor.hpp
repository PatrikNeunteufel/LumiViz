/**
 * @file DrumEditor.hpp
 * @brief Loop: the drum editor — the step grid of a basis, as a window of
 *        its own (docs/audio/Loop_Konzept.md §4d, stage 6b)
 *
 * Opens through "Edit base" on the clip (decision Patrik S108, L8 a: the
 * change applies to all clips of the basis). **Header:** basis and number of its
 * clips, bars of the pattern, "Play pattern", the peak of the sum (L6 a).
 * **Grid of the whole loop:** beats per bar, steps per beat, swing.
 * **Tracks:** per track mute, name, sound, volume, pan and its steps;
 * below them the volume per step of the clicked track.
 *
 * **The sound of a track** (stage 11c, step 2; decision K1 a, sketch
 * approved S115): the selection lists the sounds of the **Kit**, the user
 * samples under **My samples**, and below them **Instrument...** (the window
 * Instruments), **Sample file...** (with the question from S2 a) and **Record
 * sample...** (the window Record sample). If the track plays an instrument,
 * its title is in the selection, and the button **…** next to it opens a
 * small panel with **Note**, **Length**, **Play**, **Browse...** and **Edit
 * instrument...**.
 *
 * The editor does not change the loop itself: it reports the new version with
 * `edited`, the loop panel carries it out through undo and hands it back with
 * `setLoop`.
 */
#pragma once

#include "loop/Selection.hpp"
#include "loop/Editing.hpp"  // ClipPlace
#include "loop/DrumKit.hpp"  // KitOptions
#include "loop/Loop.hpp"
#include "UI/widgets/Axis.hpp"  // FollowPlayhead

#include <QPoint>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class IAudioEngine;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QMenu;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QToolButton;
class QVBoxLayout;
class QWheelEvent;

namespace lumi::loop
{

class RecordingWindow;
struct DrumKit;
class InstrumentCreator;
class InstrumentPalette;
class KitWindow;
class SoundSelection;
class GridRow;
struct Instrument;
struct Layer;

/// The grid: one row of steps per track, below it the volume per step of the
/// clicked track. A click switches a step on (full volume) or off; when dragging
/// on with the button pressed, the steps of the same track passed over get the
/// same state. In the bottom row the volume is dragged. Reported once, on release.
class StepGrid : public QWidget
{
    Q_OBJECT

public:
    explicit StepGrid(QWidget* parent = nullptr);

    void setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat);
    [[nodiscard]] const Pattern& pattern() const { return m_pattern; }
    void setTrack(int track);
    [[nodiscard]] int track() const { return m_track; }
    /// The playback marker: the step in the pattern (with fraction); below zero = none.
    void setMarker(double step);
    /// Further positions in the pattern at which the composer plays this loop at the
    /// same time — the softer clips, paler (S130, decision Patrik W8 a).
    void setSecondaryMarkers(std::vector<double> steps);
    [[nodiscard]] const std::vector<double>& secondaryMarkers() const { return m_secondaryMarkers; }

    // --- Several steps at once (stage 13b, sketch §4i) -----------------------
    // Marking works with Shift+drag (an area, also across several tracks) and
    // Ctrl+click (add or remove one step). A click into the row of bars sets the
    // insertion marker. Everything below is also triggered by keys and the
    // right-click menu.
    [[nodiscard]] const std::vector<StepPlace>& marked() const { return m_markers; }
    [[nodiscard]] bool isMarked(int track, int step) const;
    void mark(const std::vector<StepPlace>& places);
    void toggleMark(int track, int step);
    void markAll();
    /// The step at which Ctrl+V inserts (0 to the length of the pattern).
    /// Set with Shift+click into the row of bars (decision Patrik B4 b, S124).
    void setInsertMarker(int step);
    [[nodiscard]] int insertMarker() const { return m_insertMarker; }
    /// Where **Play pattern** starts and where a click into the row of bars jumps
    /// while the pattern plays (B4 b); 0 = the start.
    void setPlayhead(int step);
    [[nodiscard]] int playhead() const { return m_playhead; }
    [[nodiscard]] bool hasCopy() const { return !m_copy.empty(); }
    /// Remember the marked steps. false = nothing marked.
    bool copy();
    /// Remember and clear.
    bool cutOut();
    /// Insert what was remembered at the insertion marker, in the track in which the
    /// copied selection started; the marker moves on by the inserted length.
    /// `replace` (decision Patrik S113, V1 a) also writes the empty steps of the
    /// copy; false only adds.
    bool paste(bool replace = true);
    /// The same at a given position ("Paste here"); the marker stays.
    bool insertAt(StepPlace target, bool replace = true);
    /// Insert the marked steps once more directly after themselves.
    bool duplicate();
    bool clearMarked();
    /// Shift the marked ones; at the edge the whole selection stops (V3 a).
    /// Several steps in a row start from the position where the selection was at the
    /// first one: what it passes over on the way stays.
    bool shift(int trackOffset, int stepOffset);
    /// Shift the marked ones in time in a circle (Alt+arrow).
    bool rotate(int stepOffset);
    /// What did not fit at the last insertion; empty = everything did.
    [[nodiscard]] const QString& message() const { return m_message; }
    /// The check box "Right-click deletes" (Patrik's request S113): on = the
    /// right-click on a set step switches it off immediately; off = it always opens
    /// the menu, which has an entry for that.
    void setRightClickDeletes(bool on) { m_rightClickDeletes = on; }
    [[nodiscard]] bool rightClickDeletes() const { return m_rightClickDeletes; }
    /// Switch off a step (the menu: "Clear this step"). false = it was off.
    bool clearStep(StepPlace place);

    // --- Zoom (decision Patrik E-Z1 a, S135) — the same gestures as the timeline (S102) --
    // Ctrl+wheel zooms the time, Alt+wheel the height of the tracks, Ctrl+Alt+wheel both, around
    // the position under the mouse. The height does not go below 100 %: on the left every track
    // has controls that are this high (set by Claude, S135). "Fit": the whole pattern in
    // the width, the tracks at normal height — they are always all visible.
    static constexpr double kStepWidthMin = 4.0;
    static constexpr double kStepWidthMax = 96.0;
    static constexpr int kRowPercentMin = 100;
    [[nodiscard]] int stepWidth() const { return static_cast<int>(m_stepWidth + 0.5); }
    [[nodiscard]] int rowHeight() const { return kRowHeight * m_rowPercent / 100; }
    [[nodiscard]] int rowPercent() const { return m_rowPercent; }
    /// Zoom the time: `factor` above 1 = in. `fixedX` in the grid; the position there is
    /// reported by `zoomed` before and after — the window scrolls so that it stays put.
    void zoomTime(double factor, int fixedX);
    /// The height of the tracks in percent (100 … `Axis::kPitchMax`); emits `heightChanged`.
    void setRowPercent(int percent);
    /// **Fit:** the whole pattern to `viewWidth`, the tracks at normal height.
    void fitTo(int viewWidth);
    [[nodiscard]] bool zoomChanged() const { return stepWidth() != kStepWidth || m_rowPercent != 100; }

    // --- Geometry (also for tests) ------------------------------------------
    static constexpr int kHeaderHeight = 18;    ///< the row with the bars
    static constexpr int kRowHeight = 26;  ///< per track without zoom — as high as its header row on the left
    static constexpr int kGapHeight = 30;    ///< between the tracks and the volume (on the left: "Add track")
    static constexpr int kLoudnessHeight = 52;    ///< the volume per step
    static constexpr int kStepWidth = 12;  ///< without zoom
    static constexpr int kStepGap = 2;
    static constexpr int kBeatGap = 5;    ///< additionally between two beats
    [[nodiscard]] int xFromStep(int step) const;
    /// The playback marker in steps of the pattern; -1 = none.
    [[nodiscard]] double marker() const { return m_marker; }
    /// The step under `x`; -1 = none (a gap, outside).
    [[nodiscard]] int stepAt(int x) const;
    [[nodiscard]] int yFromTrack(int track) const { return kHeaderHeight + track * rowHeight(); }
    /// Top edge of the row with the volume per step.
    [[nodiscard]] int loudnessTop() const;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    void trackSelected(int track);
    /// The steps have changed: the pattern afterwards and a word for undo.
    void changed(const lumi::loop::Pattern& fresh, const QString& what);
    /// Marks, insertion marker or message have changed.
    void selectionChanged();
    /// A click into the row of bars has set the playhead (B4 b).
    void playheadSelected(int step);
    /// E-Z1 a: the time has been zoomed — the position under the mouse was at `xBefore`
    /// in the grid and is now at `xAfter`.
    void zoomed(int xBefore, int xAfter);
    /// E-Z1 a: the tracks have become higher or lower.
    void heightChanged();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    [[nodiscard]] int steps() const;
    void paintAt(QPoint place);
    /// The step nearest to `x` — also in a gap and at the edge.
    [[nodiscard]] int stepNear(int x) const;
    /// The track under `y`, limited to the existing ones; -1 = there is none.
    [[nodiscard]] int trackNear(int y) const;
    void frameTo(QPoint place);
    /// Apply a change of our own: show, report, set the marks.
    void apply(const Pattern& fresh, const std::vector<StepPlace>& markers, const QString& what);
    bool moveMarked(int trackOffset, int stepOffset, bool wrapAround);

    Pattern m_pattern;
    double m_stepWidth = kStepWidth;  ///< E-Z1 a: the zoom of the time
    int m_rowPercent = 100;                ///< E-Z1 a: the zoom of the height
    int m_wheelRest = 0;  ///< what the mouse wheel has not yet turned into a full notch (height zoom)
    /// How far a step reaches on average (width, spacing, share of the beat spacing).
    [[nodiscard]] double stepExtent() const;
    int m_beats = 4;
    int m_perBeat = 4;
    int m_track = -1;
    double m_marker = -1.0;
    std::vector<double> m_secondaryMarkers;  ///< W8 a: the paler markers

    /// What the pressed mouse is currently doing.
    enum class Drag
    {
        None,
        Set,   ///< switch steps on
        Delete, ///< switch steps off
        Loudness,     ///< drag the volume per step
        Frame,   ///< with Shift: mark an area
    };
    Drag m_drag = Drag::None;
    int m_dragTrack = -1;
    Pattern m_beforeDrag;

    bool m_rightClickDeletes = false;
    bool m_rightClickDeleted = false;  ///< the right-click has just cleared a step: no menu on top of that
    std::vector<StepPlace> m_markers;
    std::vector<StepPlace> m_beforeFrame;  ///< the marks at the press (with Ctrl they stay)
    StepPlace m_frameStart;
    int m_insertMarker = 0;
    int m_playhead = 0;  ///< B4 b
    StepCopy m_copy;
    int m_copyTrack = 0;  ///< the track in which the copied selection started
    QString m_message;
    // Several arrow keys in a row: computed from the state at the first press,
    // with the whole offset since then.
    Pattern m_moveBase;
    std::vector<StepPlace> m_movePlaces;
    Pattern m_moveResult;
    std::vector<StepPlace> m_moveMarkers;
    int m_moveTrack = 0;
    int m_moveStep = 0;
    bool m_moveWrapAround = false;
    bool m_moveValid = false;
};

class DrumEditor : public QWidget
{
    Q_OBJECT

public:
    explicit DrumEditor(QWidget* parent = nullptr);

    /// Show this basis of the loop. false = it does not exist (or it is not a
    /// drum kit) — the editor stays as it was.
    bool showPattern(const Loop& loop, const QString& pattern);
    /// A different version of the same loop (after a change, after undo).
    /// If the basis now has a different name, the editor follows it; if it no
    /// longer exists, the editor closes.
    void setLoop(const Loop& loop);
    [[nodiscard]] const QString& pattern() const { return m_pattern; }
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] StepGrid* grid() const { return m_grid; }

    /// The sounds of the kit for the selection per track (`kit:<Name>`).
    void setKitSounds(const QStringList& sounds);
    /// Is this pattern alone playing right now — and where is it (step in the pattern)?
    void setPlaying(bool isPlaying, double step);
    /// A sentence at the end of the header row: why Play pattern is silent right now (the composer
    /// has the audio, the sounds are being computed — stage 29d). Empty = no hint.
    void setHint(const QString& text);
    /// The marker alone, without the button Play pattern (S127, W1 a): the arrangement
    /// or the composer is playing this pattern right now; -1 = none. With `art` the
    /// visible part follows it (W3 a) — not while the scroll bar is being dragged.
    /// `beside`: the positions of the softer clips of the same loop in the composer,
    /// drawn paler (S130, W8 a); the visible part only follows `step`.
    void showMarker(double step, lumi::ui::Axis::FollowPlayhead kind, std::vector<double> beside = {});
    /// Where the grid currently is (the scroll bar), in pixels — for tests.
    [[nodiscard]] int rollX() const;
    /// The peak of the sum while something plays; below zero = no display.
    void setPeak(double peak);

    // --- What the controls trigger (also for tests) -------------------------
    void setBars(int bars);
    /// The swing offset of the pattern (stage 15a, RS1-1 a) — grid and swing of the loop
    /// are set by the loop panel (RS1 a).
    void setSwingOffset(double offset);
    void addTrack();
    void deleteTrack(int track);
    void renameTrack(int track, const QString& name);
    /// Move the track to another place (S127, decision Patrik 7b a) — also by
    /// dragging the name or right-click "Move track up/down". Steps, sound and
    /// selection go along; one undo step.
    void moveTrack(int from, int to);
    /// The row of a track (name, sound, controls); nullptr = does not exist. For tests.
    [[nodiscard]] QWidget* trackRow(int track) const;
    /// The track currently being dragged by its name, and where it would land (-1 = none).
    [[nodiscard]] int draggedTrack() const { return m_trackDrag; }
    [[nodiscard]] int trackTarget() const { return m_trackTarget; }
    /// The track plays this sound: `kit:<Name>`, `user:<name>` or the path of an
    /// audio file. If it played an instrument, it no longer does afterwards —
    /// Note and Length are back at their default.
    void setSound(int track, const QString& sound);
    void setLoudness(int track, double loudness);
    void setPan(int track, double pan);
    void setMuted(int track, bool muted);

    // --- The sound of a track: instrument, file, recording (stage 11c, step 2) ------
    /// The track plays this instrument (referred to as in a pattern). If it did not play
    /// one so far, the note is set by its kind (bass and drums C2, otherwise C4) and
    /// Length to 250 ms (K2 a); if it already played one, both stay. The sound of the
    /// track stays stored alongside.
    void setTrackInstrument(int track, const QString& soundRef);
    /// **Note** and **Length** of an instrument track; for another track nothing happens.
    void setNote(int track, int height);
    void setDuration(int track, int ms);
    /// Take a selected audio file (decision S2 a): copied to the user samples
    /// (`user:<name>`) or left in place (its path). false = the copy failed.
    bool takeSampleFile(int track, const QString& filePath, bool copy);
    /// **Play** in the panel behind "…": audition one hit of the track
    /// (`trackToneRequested`). false = the track does not play an instrument.
    bool playTrack(int track);
    /// **Instrument...** and **Browse...**: open the window Instruments for this
    /// track (it is created the first time); **Use** there puts the instrument into
    /// the track. `showWindow` false only fills it (for tests).
    /// false = the track does not exist.
    bool openPalette(int track, bool showWindow = true);
    /// The window; nullptr as long as it has never been opened.
    [[nodiscard]] InstrumentPalette* palette() const;
    /// **Edit instrument...**: open the creator with the instrument of the track.
    /// If it saves, the track refers to what it saved afterwards. false = the
    /// track does not play an instrument, or it cannot be found.
    bool openCreator(int track, bool showWindow = true);
    [[nodiscard]] InstrumentCreator* creator() const;
    /// **Edit sound...** (stage 11c, step 3; decision K1 a): turn what the track
    /// plays into an instrument and open it in the creator. A kit sound, a user
    /// sample or an audio file becomes a new instrument of the kind Drums with one
    /// sample layer (`instrumentFromSound`) — nothing changes in the loop until the
    /// creator saves: then the track plays the instrument, the note at the Root note
    /// of the layer, Length as long as the recording (K2 a). If the track already
    /// plays an instrument, it is the same as Edit instrument.... false = the track
    /// plays nothing.
    bool editSound(int track, bool showWindow = true);
    /// The instrument that "Edit sound..." makes from a sound: one sample
    /// layer that plays the recording at C4 as it is.
    [[nodiscard]] static Instrument instrumentFromSound(const QString& sound);
    /// Who provides the audio engine that "Record sample" records with — here
    /// and in the creator.
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// **Record sample...**: open the window (from scratch); what is saved there with
    /// Save and use is the sound of the track afterwards. false = the track does not
    /// exist.
    bool openRecording(int track, bool showWindow = true);
    [[nodiscard]] RecordingWindow* recordingWindow() const;
    /// The button **…** of an instrument track: the panel with Note, Length, Play,
    /// Browse..., Edit instrument.... false = the track does not play an instrument.
    bool openDetail(int track, bool showWindow = true);
    /// The panel; nullptr as long as it has never been opened.
    [[nodiscard]] QWidget* detail() const { return m_detail; }
    /// The track the panel currently applies to; -1 = none.
    [[nodiscard]] int detailTrack() const { return m_detailTrack; }
    /// What the selection "Sound" of a track offers, from top to bottom: per sound
    /// its ref, the headings as `[Kit]`, `[My samples]`, the three ways below them
    /// by their text; the instrument of a track as `instrument:<Ref>`.
    /// Separators are left out.
    [[nodiscard]] QStringList soundLines(int track) const;

    // --- Kits (stage 21b; decisions K1 a to K5 a, sketch shown S123) ---------
    // In the header the button **Kit: <title> ▾** (after a manual change with
    // "(changed)", K4 a); its menu: Built-in kits, My kits, Save as kit...,
    // Edit kits... (the window Kits, stage 21c). Below them two check boxes (K10 a, S124)
    // that the program remembers: Add all roles of the kit, Remove empty tracks the
    // kit doesn't have. A track whose role the kit does not have carries a * in the
    // hint color in its label; a line below the grid says what it means (K11 a). Per
    // track the label **Role**: a click selects the role; a guessed one is in
    // parentheses, one the kit does not have is struck through (K2 a). **Add track**
    // offers the roles of the kit that no track has.

    /// Apply the kit (`applyKit`, DrumKit.hpp): every track gets the sound of its
    /// role, the steps stay; with the check boxes (`kitOptions`) missing roles are
    /// added and empty foreign tracks are dropped — one undo step.
    /// false = no kit with this name.
    bool applyKit(const QString& soundRef);
    /// Set the role of a track; empty = none. An invalid one is not set.
    void setRole(int track, const QString& role);
    /// Create a track for a role of the kit, with its sound and empty steps
    /// (Add track, K2 a). -1 = the pattern refers to no kit, or the kit does not have the role.
    int trackFromKit(const QString& role);
    /// **Save as kit...**: save the tracks as a user kit with this title
    /// (`kitFromPattern`); afterwards the pattern refers to it. Empty = not saved
    /// (not a valid name, or taken and `overwrite` off); otherwise the ref.
    QString saveAsKit(const QString& title, bool overwrite = false);
    /// What the button Kit shows.
    [[nodiscard]] QString kitText() const;
    /// The roles of the kit that no track has (the entries at the top of Add track).
    [[nodiscard]] QStringList missingRoles() const;
    /// The label Role of a track as it is displayed.
    [[nodiscard]] QString roleLabel(int track) const;
    /// Is the label struck through (the role is missing in the kit)?
    [[nodiscard]] bool roleMissingInKit(int track) const;
    /// The menu of the button Kit from top to bottom: headings as
    /// `[Built-in kits]`, `[My kits]`, per kit its ref (the selected one with
    /// `*` in front), then the entries by their text.
    [[nodiscard]] QStringList kitLines() const;
    /// What the last kit change did (the line below the header); empty = none.
    [[nodiscard]] QString kitMessage() const;
    /// The two check boxes in the menu (K10 a); the program remembers them, both are initially on.
    [[nodiscard]] static KitOptions kitOptions();
    static void setKitOptions(const KitOptions& options);
    /// The line below the grid that explains the *; empty = no track without a counterpart in the kit.
    [[nodiscard]] QString foreignLine() const;
    // --- Size and placement (S125, Offene_Punkte §6 Loop) -------------------
    /// The window remembers size and placement when hidden and restores them when
    /// built. The test exe turns this off (otherwise the outcome of the tests would
    /// depend on what was last set in the program).
    static void setGeometryRemembered(bool on);
    /// Remember size and placement now (called on hiding; for tests).
    void rememberGeometry() const;

    // --- Effects during playback (decision Patrik E1 a, S124) -----------------
    // Play pattern plays with the effects of the reference clip: the one marked in the
    // loop if it plays this pattern, otherwise the first one of the basis. The button
    // **FX** in the header switches its chain on or off — the same switch as in the
    // loop (the marker "fx" is dimmed then).
    /// Which clip is marked in the loop (the panel says so); empty = none.
    void setMarkedClip(std::optional<ClipPlace> place);
    /// The clip whose effects apply; empty = the basis has no clip.
    [[nodiscard]] std::optional<ClipPlace> referenceClip() const;
    /// The button FX: set the switch of the reference clip (one undo step).
    /// false = no reference clip, or it was already set that way.
    bool setEffectsOn(bool on);
    /// **Edit kits...** (stage 21c, K7 a): open the window Kits, on the kit of the
    /// pattern (otherwise the first one). `showWindow` false only fills it (for tests).
    void openKits(bool showWindow = true);
    /// The window; nullptr as long as it has never been opened.
    [[nodiscard]] KitWindow* kitWindow() const;
    /// The right-click menu of a track (Edit sound, Rename track..., Remove
    /// track); public for tests (S125), shown through `lumi::ui::showMenu`.
    void trackMenu(int track, QPoint place);
    /// After an import (S125): read the tracks with their Sound selection, the window
    /// Instruments and the list in the window Kits again.
    void rereadOwn();

Q_SIGNALS:
    /// A change is complete: the new version of the loop and a word for undo.
    void edited(const lumi::loop::Loop& fresh, const QString& what);
    /// "Play pattern" / "Stop": play this pattern alone, or stop.
    void playRequested(bool play);
    /// Audition one hit of this track of the pattern (Play in the panel behind "…").
    void trackToneRequested(const QString& pattern, int track);
    /// A click into the row of bars (B4 b): if the pattern plays alone, it jumps there.
    void playheadSelected(int step);
    /// The creator and the window Instruments want to hear a tone of an instrument.
    void instrumentToneRequested(const QString& soundRef, int height);
    /// The creator auditions (since stage 24d with the notes according to *Play as*):
    /// `soundingMs` > 0 from "Repeat note" — how long it may sound.
    void instrumentPreviewRequested(const QString& soundRef, const Pattern& notes, int soundingMs);
    /// A file that a sound refers to has been rewritten (an instrument in the
    /// creator, a recording under the same name): whoever plays loads it again.
    void soundsChanged();
    /// The creator needs the data of a recording: decode and remember, while still in the signal.
    void sampleRequested(const QString& soundRef);
    /// The window Instruments asks for undo (false) or redo (true).
    void undoRequested(bool repeat);
    /// The window Kits wants to hear hits: one per track, one beat after another.
    void kitAuditionRequested(const std::vector<lumi::loop::Track>& tracks);

protected:
    /// A click into the header row of a track selects it.
    bool eventFilter(QObject* object, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    /// Esc cancels the dragging of a track.
    void keyPressEvent(QKeyEvent* event) override;

private:
    /// The controls of a track, to the left of its row in the grid.
    struct TrackRow
    {
        QWidget* series = nullptr;
        QToolButton* muted = nullptr;
        QLabel* name = nullptr;
        QToolButton* role = nullptr;  ///< the label Role (stage 21b)
        SoundSelection* sound = nullptr;
        QToolButton* more = nullptr;  ///< "…": visible only on an instrument track
        QSlider* loudness = nullptr;
        QSlider* pan = nullptr;
    };
    void setupUI();
    /// Fill header, grid and tracks from `m_loop` again.
    void showAll();
    void buildTracks(const Pattern& pattern);
    /// E-Z1 a: the header rows of the tracks as high as the tracks in the grid, and the area around them too.
    void fitTrackHeight();
    /// What was chosen in the selection: a sound — or one of the three ways below.
    void soundSelected(int track, const QString& choice);
    void askForSampleFile(int track);
    void selectTrack(int track);
    /// Fill the panel behind "…" from the track; if it no longer plays an instrument, it closes.
    void showDetail();
    [[nodiscard]] const Pattern* basis() const { return m_loop.findPattern(m_pattern); }
    /// The track of the pattern shown; nullptr = it does not exist.
    [[nodiscard]] const Track* trackAt(int track) const;
    /// Change a track and report the new version. false = it does not
    /// exist, or nothing has changed.
    bool changeTrack(int track, const QString& what, const std::function<void(Track&)>& action);

    /// Dragging a track by its name (7b a): determine the target under the mouse
    /// and set the line; `end` = released (move) or cancelled.
    void dragTrackTo(QPoint global);
    void finishTrackDrag(bool applyMove);

    Loop m_loop;
    QString m_pattern;
    QStringList m_kitSounds;
    bool m_playing = false;
    int m_trackDrag = -1;            ///< the track being dragged by its name (7b)
    int m_trackTarget = -1;           ///< the index at which it would land
    QPoint m_trackDragStart;         ///< where the press happened (global)
    QWidget* m_trackDropLine = nullptr;  ///< the line that shows where it lands
    std::function<IAudioEngine*()> m_engineProvider;
    QPointer<InstrumentPalette> m_palette;
    QPointer<InstrumentCreator> m_creator;
    QPointer<RecordingWindow> m_recording;
    QPointer<KitWindow> m_kits;
    int m_paletteTrack = -1;   ///< the window Instruments selects for this track; -1 = none
    int m_creatorTrack = -1;   ///< the instrument of this track is open in the creator
    /// "Edit sound..." has opened a new instrument for this track: with the first
    /// Save it becomes an instrument track — if it still plays
    /// `m_convertSound` then. -1 = nothing is pending.
    int m_convertTrack = -1;
    QString m_convertSound;
    /// Create the creator if it does not exist yet.
    void setUpCreator();
    /// The length of the recording of a sample layer from Sample start, within the limits of Length.
    [[nodiscard]] int recordingMs(const Layer& layer);
    int m_recordingTrack = -1;  ///< "Record sample" records for this track
    QWidget* m_detail = nullptr;  ///< the panel behind "…"
    int m_detailTrack = -1;
    QComboBox* m_detailNote = nullptr;
    QSpinBox* m_detailDuration = nullptr;
    QLabel* m_detailTitle = nullptr;

    // --- Kits (stage 21b)
    QPushButton* m_kitButton = nullptr;
    QLabel* m_kitLine = nullptr;
    QString m_kitMessage;
    /// The kit the pattern shown refers to. false = none, or it is missing.
    bool currentKit(DrumKit& kit) const;
    void showKit();
    void fillKitMenu(QMenu* menu);
    void roleMenu(int track);
    void newTrackClicked();

    QLabel* m_basisName = nullptr;
    QLabel* m_users = nullptr;
    QSpinBox* m_bars = nullptr;
    QPushButton* m_play = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_hint = nullptr;
    GridRow* m_gridRow = nullptr;  ///< grid of the loop and swing offset (stage 15a)
    QVBoxLayout* m_trackColumn = nullptr;
    std::vector<TrackRow> m_tracks;
    QPushButton* m_newTrack = nullptr;
    QLabel* m_loudnessName = nullptr;
    QLabel* m_emptyHint = nullptr;  ///< shown as long as the pattern has no track
    QLabel* m_foreignLine = nullptr;   ///< „* not in the kit …" (K11 a)
    QLabel* m_selectionLine = nullptr; ///< how to mark — or what is marked and what the keys do
    QCheckBox* m_rightClickDeletes = nullptr;  ///< „Right-click deletes"
    QCheckBox* m_repeat = nullptr;    ///< „Repeat when lengthening" (B2 a)
    std::optional<ClipPlace> m_marked;  ///< E1 a: the clip marked in the loop
    QPushButton* m_fx = nullptr;         ///< E1 a: the button FX
    void showFx();
    void showSelection();
    QScrollArea* m_scrollArea = nullptr;
    StepGrid* m_grid = nullptr;
};

}  // namespace lumi::loop
