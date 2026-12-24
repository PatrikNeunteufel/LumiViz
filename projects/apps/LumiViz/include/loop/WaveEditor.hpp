/**
 * @file WaveEditor.hpp
 * @brief Loop: the **Wave editor** — file, excerpt, placement, gain, fades and the
 *        Expression lane of a wave pattern, as a window of its own (docs/audio/Loop_Konzept.md
 *        §4p, stage 15d; sketch SK15-1 a approved, Patrik S168)
 *
 * Like the drum and instrument editors: one window in which the base changes. **Header:** Base
 * with the number of its clips, Fit, Bars, Play pattern, FX, Peak. **File row:** File (the
 * ref, length, rate, channels), Browse..., Record..., Edit sample..., Gain, Fade in, Fade
 * out. **Tempo row:** Reference tempo, Set to loop tempo, Follow tempo, Pitch method.
 * **Grid row:** the grid of the loop (without Swing offset). **Canvas** (`WaveCanvas`)
 * over a bar ruler: the Expression lane at the top, the wave in the middle, the Autotune lane
 * at the bottom.
 *
 * **Autotune lane** (stage 15i, WV4 a): the measured pitch (pYIN, measured in the background and
 * remembered per file) dashed, the corrected one fine above it, the target notes as boxes; below
 * the canvas Key, Scale, *Detect notes*, Strength, Speed and *Selected section only*. If
 * *Detect notes* finds a voice, the editor suggests *Voice* (WV6 a).
 *
 * *Follow tempo* (stage 15j) stretches to the tempo of the loop; the wave then shows the file
 * stretched, handles and target notes follow.
 *
 * It does not change the loop itself: it reports the new version with `edited`, the
 * Loop panel carries it out via undo and returns it with `setLoop`.
 */
#pragma once

#include "loop/Editing.hpp"  // ClipPlace
#include "loop/Loop.hpp"
#include "loop/PYin.hpp"        // Pitch contour
#include "loop/ToneJob.hpp"  // Dekodierer

#include <QPointer>
#include <QRectF>
#include <QString>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

class IAudioEngine;
class QPainter;
class QTimer;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QScrollBar;
class QSpinBox;

namespace lumi::loop
{

class RecordingWindow;
class GridRow;

/// What there is to show of an audio file: its peaks and what it is.
struct WaveImage
{
    /// Per `kPeakFrames` samples the magnitude of the largest peak (both sides), 0 … 1.
    std::vector<float> peaks;
    double seconds = 0.0;  ///< the length of the file; 0 = not readable
    int rate = 0;           ///< its sample rate (from the header of a WAV); 0 = unknown
    int channels = 0;        ///< its channels (from the header of a WAV); 0 = unknown

    /// One peak covers this many samples at `kImageRate`.
    static constexpr int kPeakFrames = 256;
    /// Files are decoded for display at this rate.
    static constexpr int kImageRate = 22050;
};

/// Compute the image of a file: decoded via `decoder` (up to `maxSeconds`), rate and
/// channels from the header if it is a WAV. Empty (seconds 0) = not readable.
[[nodiscard]] WaveImage waveImageOf(const QString& file, const Decoder& decoder, double maxSeconds = 3600.0);
/// The largest peak between the seconds `from` and `to` of the file; 0 outside.
[[nodiscard]] float wavePeak(const WaveImage& image, double from, double to);

/// The canvas: bar ruler, lanes Expression and Pitch, wave, Autotune lane. It scrolls
/// horizontally by itself (`setRoll`); it keeps its pattern until release, then it reports it
/// once.
///
/// Wave: the excerpt in color, the rest of the file gray, hatched outside the
/// pattern. The excerpt is dragged at its edges (the tone stays where it is); inside
/// it the whole wave is moved — it snaps to steps, to fractions with Shift.
/// Lanes as in the instrument editor: a click sets a point on the step (freely with
/// Alt) and keeps dragging it, a point can be dragged, a double click removes it;
/// the menu has *Delete point* and *Clear lane*. Pitch (stage 15f) shows ±`kPitchRange`
/// semitones and snaps to whole semitones, with Shift to hundredths. A click in the ruler
/// selects the position where *Play pattern* starts.
///
/// Autotune lane (stage 15i): a click selects a target note; dragging moves it in time
/// and in semitones (in cents with Shift), at its edges it is shortened or lengthened;
/// dragging on a free area creates a new one (tone under the mouse, Strength and Speed from the
/// default); Ctrl+click splits it, a double click or Del removes it; the menu has *Split
/// here*, *Join with next*, *Delete note*, *Clear notes*.
class WaveCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit WaveCanvas(QWidget* parent = nullptr);

    void setPattern(const Pattern& pattern, const Loop& loop);
    [[nodiscard]] const Pattern& pattern() const { return m_pattern; }
    void setImage(WaveImage image);
    [[nodiscard]] const WaveImage& image() const { return m_image; }
    /// The measured pitch contour of the file (stage 15i); empty = none (yet).
    void setContour(PitchContour contour);
    [[nodiscard]] const PitchContour& contour() const { return m_contour; }
    /// The selected target note (slot in `autotune.sections`); −1 = none.
    [[nodiscard]] int selectedNote() const { return m_note; }
    void selectNote(int note);
    /// The playhead in the pattern (step with fraction); below zero = none.
    void setMarker(double step);
    [[nodiscard]] double marker() const { return m_marker; }

    // --- Position and dimensions (also for tests) ----------------------------------------
    [[nodiscard]] double stepWidth() const { return m_stepWidth; }
    void setStepWidth(double pixel);
    /// The whole pattern across the width.
    void fitTo();
    /// The first visible step.
    [[nodiscard]] double roll() const { return m_roll; }
    void setRoll(double step);
    [[nodiscard]] double steps() const;
    [[nodiscard]] double xFromStep(double step) const;
    [[nodiscard]] double stepOfX(double x) const;
    /// Where the second `seconds` of the file lies in the pattern, in steps.
    [[nodiscard]] double stepOfFile(double seconds) const;
    /// The end of the excerpt in seconds of the file (with `end` 0 the end of the file).
    [[nodiscard]] double excerptEnd() const;

    static constexpr int kRulerHeight = 18;
    static constexpr int kLaneHeight = 40;
    static constexpr int kAutotuneHeight = 120;
    /// The Autotune lane shows at least this many semitones (chosen by Claude, 15i).
    static constexpr int kAutotuneToneMin = 12;
    static constexpr int kHandleReach = 5;  ///< an edge is grabbed from this far beside it
    /// The Pitch lane shows this many semitones up and down (chosen by Claude, 15f);
    /// what goes further is shown truncated at the border.
    static constexpr double kPitchRange = 12.0;
    [[nodiscard]] int laneTop(ControlLane lane = ControlLane::Expression) const
    {
        return kRulerHeight + (lane == ControlLane::Pitch ? kLaneHeight : 0);
    }
    [[nodiscard]] int waveTop() const { return kRulerHeight + 2 * kLaneHeight; }
    [[nodiscard]] int waveBottom() const { return height() - kAutotuneHeight; }
    /// The lane under `y`: Expression or Pitch; if `y` is in neither, `*hit` is false.
    [[nodiscard]] ControlLane laneAt(int y, bool* hit = nullptr) const;

    /// The value of the lane under `y` (Pitch to whole semitones, with `fine` to hundredths); the
    /// point under the place (−1 = none).
    [[nodiscard]] double laneValueOfY(int y, ControlLane lane = ControlLane::Expression, bool fine = false) const;
    [[nodiscard]] int lanePointAt(QPoint place, ControlLane lane = ControlLane::Expression) const;

    // --- Autotune lane (stage 15i) -------------------------------------------------
    [[nodiscard]] int autotuneTop() const { return waveBottom(); }
    /// The lowest and highest tone shown (MIDI): from measurement and target notes, at least
    /// `kAutotuneToneMin` semitones.
    [[nodiscard]] int lowestTone() const { return m_lowestTone; }
    [[nodiscard]] int highestTone() const { return m_highestTone; }
    [[nodiscard]] double yOfMidi(double midi) const;
    [[nodiscard]] double midiOfY(double y) const;
    [[nodiscard]] double xOfFile(double seconds) const { return xFromStep(stepOfFile(seconds)); }
    [[nodiscard]] double fileOfX(double x) const;
    /// The target note under the place (−1 = none).
    [[nodiscard]] int noteAt(QPoint place) const;
    /// Does the contour find at least one sung frame in the excerpt (or between `from` and `to`,
    /// seconds of the file)? Without a contour false.
    [[nodiscard]] bool sungInExcerpt() const;
    [[nodiscard]] bool sungBetween(double from, double to) const;

Q_SIGNALS:
    /// A drag is finished: the new pattern and a word for undo.
    void changed(const lumi::loop::Pattern& fresh, const QString& what);
    /// A click in the ruler: *Play pattern* starts there.
    void playheadSelected(int step);
    /// The width of a step has changed (Ctrl+wheel, Fit) — the scroll bar follows.
    void scaleChanged();
    /// Another target note is selected (−1 = none) — Strength and Speed show it.
    void noteSelected(int note);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    enum class Drag
    {
        None,
        Start,  ///< the left edge of the excerpt
        End,    ///< the right edge
        Placement,    ///< the whole wave
        Point,   ///< a point of a lane (`m_lane`)
        Note,        ///< a target note, in time and tone
        NoteStart,  ///< its left edge
        NoteEnd,    ///< its right edge
        NewNote,    ///< a new one, drawn on a free area
    };
    /// What can be grabbed in the Autotune lane under the place.
    [[nodiscard]] Drag noteHandleAt(QPoint place, int* note) const;
    void dragNote(QPoint place, bool fine);
    void computeToneRange();
    void drawAutotune(QPainter& p, const QRectF& lane);
    void noteMenu(QContextMenuEvent* event);
    /// Value and position of a lane: bottom, top, the value without points.
    [[nodiscard]] static double laneBottom(ControlLane lane);
    [[nodiscard]] static double laneUpperLimit(ControlLane lane);
    [[nodiscard]] double yOfValue(ControlLane lane, double value) const;
    /// What can be grabbed in the wave under the place.
    [[nodiscard]] Drag handleAt(QPoint place) const;
    void showCursor(QPoint place);
    void dragWave(QPoint place, bool free);
    void dragLanePoint(QPoint place, bool free, bool fine);
    [[nodiscard]] double stepMs() const { return m_stepMs; }
    /// A step holds this many seconds of the file — with *Follow tempo* times the factor (15j).
    [[nodiscard]] double filePerStep() const { return m_stepMs / 1000.0 * m_tempo; }
    void notify(const QString& what);

    Pattern m_pattern;
    Pattern m_before;  ///< before the drag — only what has changed is reported
    double m_stepMs = 125.0;  ///< one step at the tempo of the loop
    double m_tempo = 1.0;        ///< Stage 15j: `waveTempoFactor` of the pattern
    int m_stepsPerBar = 16;
    WaveImage m_image;
    double m_marker = -1.0;
    double m_stepWidth = 12.0;
    double m_roll = 0.0;
    Drag m_drag = Drag::None;
    int m_point = -1;          ///< while dragging a point: its slot in the lane
    ControlLane m_lane = ControlLane::Expression;  ///< the lane of this point
    double m_dragStep = 0.0;  ///< where the drag started, in steps
    // Stage 15i
    PitchContour m_contour;
    int m_note = -1;            ///< the selected target note
    int m_lowestTone = 48;
    int m_highestTone = 72;
    double m_dragSecond = 0.0;  ///< where a drag in the Autotune lane started, in seconds of the file
    double m_dragMidi = 0.0;     ///< and on which tone
};

class WaveEditor : public QWidget
{
    Q_OBJECT

public:
    explicit WaveEditor(QWidget* parent = nullptr);
    ~WaveEditor() override;

    /// Show this base of the loop. false = it does not exist (or it is not a
    /// wave pattern) — the editor stays as it was.
    bool showState(const Loop& loop, const QString& pattern);
    /// Another version of the same loop (after a change, after undo). If the
    /// base now has another name, the editor follows it; if it no longer exists, the editor closes.
    void setLoop(const Loop& loop);
    [[nodiscard]] const QString& pattern() const { return m_pattern; }
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] WaveCanvas* area() const { return m_canvas; }
    [[nodiscard]] GridRow* gridRow() const { return m_gridRow; }

    /// What the file is decoded with for display (the Loop panel passes in the one of the engine).
    /// Without it the canvas shows no wave.
    void setDecoder(Decoder decoder);
    /// Whoever names the engine through which the *Record sample* window plays (stage 15e).
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// *Edit sample...*: open the user sample in the *Record sample* window (as in the
    /// Instrument Creator). If that window saves it, the new version applies afterwards — under a new name
    /// (*Save as...*) the pattern refers to that one; what was cut off at the front moves the
    /// excerpt along, the tone stays where it is. false = not a user sample, not readable
    /// or longer than the window holds. `showWindow` false only fills it (for tests).
    bool openSampleEdit(bool showWindow = true);
    [[nodiscard]] RecordingWindow* recordingWindow() const;
    /// A sentence in the File row: why Play pattern is silent right now. Empty = none.
    void setHint(const QString& text);

    /// Is this pattern playing alone right now — and where is it (step in the pattern)?
    void setPlaying(bool isPlaying, double step);
    /// The playhead alone, without the Play pattern button; −1 = none.
    void showMarker(double step);
    /// The peak of the sum while something is playing; below zero = no display.
    void setPeak(double peak);
    /// Which clip in the loop is marked (E1 a); empty = none.
    void setMarkedClip(std::optional<ClipPlace> place);
    [[nodiscard]] std::optional<ClipPlace> referenceClip() const;
    /// The FX button: the switch of the reference clip. false = no reference clip, or it was already set that way.
    bool setEffectsOn(bool on);

    // --- what the controls trigger (also for tests) ------------------------
    void setBars(int bars);
    /// Set a ref as the file (`user:`, `lib:` or a path).
    void setFile(const QString& soundRef);
    /// What Browse... does after the prompt S2 a: copy to the user samples and set
    /// `user:<name>`, or the path. false = could not be copied; the pattern stays.
    bool takeFile(const QString& filePath, bool copy);
    void setGain(double db);
    void setFadeIn(double ms);
    void setFadeOut(double ms);
    void setReferenceBpm(double bpm);
    /// *Set to loop tempo*.
    void setReferenceToLoop();
    /// *Follow tempo* (stage 15j): stretched to the tempo of the loop, the pitch stays.
    void setFollowsTempo(bool on);
    void setPitchKind(PitchKind kind);

    // --- Autotune lane (stage 15i) ---------------------------------------------------
    /// Key and Scale for *Detect notes*.
    void setMusicalKey(int rootNote, Scale scale);
    /// Strength (0 … 1) and Speed (ms): of the selected target note, without a selection the default on the pattern.
    void setStrength(double strength);
    void setSpeed(double ms);
    /// *Detect notes*: the target notes anew in the excerpt — with *Selected section only* and a selected note
    /// only within its time. false = nothing measured yet or nothing found.
    bool detectNotes();
    void setSelectedOnly(bool on);
    /// Has the contour been measured? And wait until it has (tests).
    [[nodiscard]] bool pitchReady() const;
    void waitForPitch();
    /// Has *Detect notes* found a voice while *General* applies? Then *Use Voice* is shown.
    [[nodiscard]] bool voiceSuggested() const;
    [[nodiscard]] QString autotuneHint() const;

    /// How the file is shown in the row: title, length, rate, channels (for tests).
    [[nodiscard]] QString fileText() const;
    [[nodiscard]] QString fileInfoText() const;
    /// The hint after Follow tempo: "plays 1.25× as fast when on".
    [[nodiscard]] QString tempoHint() const;

    /// Remember size and position (like the other editors); off in the test exe.
    static void setGeometryRemembered(bool on);

Q_SIGNALS:
    /// A change is finished: the new version of the loop and a word for undo.
    void edited(const lumi::loop::Loop& fresh, const QString& what);
    /// „Play pattern" / „Stop".
    void playRequested(bool play);
    /// A click in the ruler: if the pattern is playing alone, it jumps there.
    void playheadSelected(int step);
    /// *Edit sample...* has rewritten the file: whoever is playing reloads the sound.
    void soundsChanged();
    /// *Record...* (stage 15k-1): record into this pattern, along with the running loop.
    void recordingRequested();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void setupUI();
    void showAll();
    void showFx();
    void loadImage();
    void fitScrollBars();
    [[nodiscard]] const Pattern* basis() const { return m_loop.findPattern(m_pattern); }
    /// Change the pattern and report it; false = nothing changed.
    bool change(const QString& what, const std::function<void(Pattern&)>& modification);
    /// What the *Record sample* window has saved.
    void takeEdited(const QString& soundRef, double trimmedFrontMs);
    /// Stage 15i: measure the contour of the file (in the background, remembered per content).
    void startPitch(const QString& file, const QString& status);
    void pollPitch();
    void showAutotune();

    struct Measurement;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = nothing is being measured
    QTimer* m_measurementDoneTimer = nullptr;
    QString m_contourSource;  ///< which file (and which status) the contour applies to
    bool m_voiceSuggestion = false;
    QComboBox* m_rootNote = nullptr;
    QComboBox* m_scale = nullptr;
    QPushButton* m_detect = nullptr;
    QSpinBox* m_strength = nullptr;
    QSpinBox* m_speed = nullptr;
    QCheckBox* m_selectedOnly = nullptr;
    QLabel* m_autotuneHint = nullptr;
    QPushButton* m_useVoice = nullptr;

    std::function<IAudioEngine*()> m_engineProvider;
    QPointer<RecordingWindow> m_recording;
    QString m_edited;  ///< the sample opened by *Edit sample...*
    QLabel* m_hint = nullptr;

    Loop m_loop;
    QString m_pattern;
    bool m_playing = false;
    bool m_shown = false;
    std::optional<ClipPlace> m_marked;
    Decoder m_decoder;
    QString m_imageSource;  ///< which file (and which status) the image applies to

    QLabel* m_basisName = nullptr;
    QLabel* m_users = nullptr;
    QSpinBox* m_bars = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_fx = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_file = nullptr;
    QLabel* m_fileInfo = nullptr;
    QPushButton* m_browse = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_sampleEdit = nullptr;
    QDoubleSpinBox* m_gain = nullptr;
    QSpinBox* m_fadeIn = nullptr;
    QSpinBox* m_fadeOut = nullptr;
    QDoubleSpinBox* m_reference = nullptr;
    QPushButton* m_referenceToLoop = nullptr;
    QCheckBox* m_follows = nullptr;
    QLabel* m_followsHint = nullptr;
    QComboBox* m_pitch = nullptr;
    GridRow* m_gridRow = nullptr;
    WaveCanvas* m_canvas = nullptr;
    QScrollBar* m_rollX = nullptr;
    QLabel* m_help = nullptr;
};

}  // namespace lumi::loop
